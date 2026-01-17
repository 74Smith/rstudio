import {
  rootPath,
  SBOM_TYPE,
  checkForSnyk,
  createEmptyBom,
  BOM,
  workbenchVersion,
  findRoot,
} from "./preflight";
import { resolve as resolvePath } from "path";
import { spawn } from "child_process";
import { MANAGED_PROJECTS } from "./managed-projects";
import { EXTERNAL_REPOS } from "./external-repos";
import { Component, Dependency } from "./bom.schema";
import { writeFileSync } from "fs";
import { UNMANAGED_DEPENDENCIES } from "./unmanaged-dependencies";
import { createCargoSbom } from "./snyk-boms-rust";

// split up enabled and disabled dependencies, since the disabled ones need to be
// "manually" added to the sbom. Snyk won't generate boms for these, but they still
// exist as dependencies
const ENABLED_DEPENDENCIES = UNMANAGED_DEPENDENCIES.filter((dep) => !dep.disabled);
const DISABLED_DEPENDENCIES = UNMANAGED_DEPENDENCIES.filter((dep) => dep.disabled);

(async () => {
  // check for the snyk tool
  await checkForSnyk();

  // monotonically increasing dependency index for uniqueness
  let depIndex = 1;
  const completeBom = createEmptyBom();

  // use the calendar version file to notate this SBOM
  const calendarVersion = workbenchVersion();
  completeBom.metadata.component["bom-ref"] = `1-posit-workbench@${calendarVersion}`;
  console.log(`workbench version: ${calendarVersion}`);

  const managedBoms = await Promise.all<BOM>(
    MANAGED_PROJECTS.map((project) =>
      project.rust
        ? createCargoSbom(project)
        : new Promise((resolve) => {
            const resolvedDirectory = resolvePath(rootPath, project.path);
            console.info(`(Managed) creating bom for: "${project.name}"`);
            const proc = spawn("snyk", ["sbom", `--format=${SBOM_TYPE}`, resolvedDirectory]);

            let buffer = "";
            let errBuffer = "";
            proc.stdout.on("data", (chunk: Buffer) => {
              buffer += chunk.toString("utf8");
            });
            proc.stderr.on("data", (chunk: Buffer) => {
              errBuffer += chunk.toString("utf8");
            });
            proc.on("close", (code) => {
              if (code === 0) {
                console.info(`(Managed) created bom for: "${project.name}"`);
                try {
                  resolve(JSON.parse(buffer));
                } catch (e) {
                  console.error(`(Managed) Error parsing BOM for: "${project.name}": ${e}`);
                  resolve(createEmptyBom());
                }
              } else {
                console.error(`(Managed) Failed to create bom for: "${project.name}"`);
                // return an empty bom so the overall process can continue
                console.error(buffer);
                console.error(errBuffer);
                resolve(createEmptyBom());
              }
            });
          })
    )
  );

  // add a manual root node here for all of the subprojects to count as dependencies
  const rootDependency: Required<Dependency> = {
    ref: completeBom.metadata.component["bom-ref"],
    dependsOn: [],
  };
  completeBom.dependencies.push(rootDependency);

  for (const [b, bom] of managedBoms.entries()) {
    const dep = MANAGED_PROJECTS[b];
    // find the "root dependency" from the "component" in the metadata
    // the bom-ref from that component will go into the root node's "dependsOn" list
    const [, , bomRoot] = findRoot(bom, dep.name);
    if (!bomRoot) {
      continue;
    }

    // the roots here need a prefix, but otherwise the name is automatically generated
    rootDependency.dependsOn.push(`${depIndex}-${bomRoot.ref}`);

    // these also need to be added as component, otherwise they won't be visible in
    // the dependency graph
    const component: Component = {
      ...bom.metadata.component,
      "bom-ref": `${depIndex}-${bomRoot.ref}`,
      name: dep.name,
      type: "application",
    };

    // rename any purls that are just "pkg:npm/package.json" since those are
    // likely to cause a name conflict -- they should be unique
    // they should ACTUALLY be renamed in the package.json files themselves, but oh well
    if (component.purl === "pkg:npm/package.json") {
      component.purl = `pkg:npm/${dep.name.toLowerCase().replace(/ /, "-")}@1.0.0`;
    }

    completeBom.components.unshift(component);

    // rename everything in the dependsOns to match the rename we do in the next step
    for (const bomDep of bom.dependencies) {
      bomDep.dependsOn = bomDep.dependsOn || [];
      for (const [n, name] of bomDep.dependsOn.entries()) {
        bomDep.dependsOn[n] = `${depIndex}-${name}`;
      }
    }

    // rename
    if (bom.dependencies?.length) {
      Array.prototype.push.apply(
        completeBom.dependencies,
        bom.dependencies.map((dep) => {
          return { ...dep, ref: `${depIndex}-${dep.ref}` };
        })
      );
    }
    if (bom.components?.length) {
      Array.prototype.push.apply(
        completeBom.components,
        bom.components.map((comp) => {
          return { ...comp, "bom-ref": `${depIndex}-${comp["bom-ref"]}` };
        })
      );
    }
    depIndex++;
  }

  // append the external repos as components and dependencies for the overall bom
  // this may or may not be totally accurate, but it'll at least list them as present
  for (const externalRepo of EXTERNAL_REPOS) {
    const ref = `${depIndex}-${externalRepo.name}@${externalRepo.version}`;

    const comp: Component = { ...externalRepo };
    // @ts-ignore have to delete the path property since it's not in the schema
    delete comp.path;
    completeBom.components.push({
      ...comp,
      "bom-ref": ref,
    });
    rootDependency.dependsOn.push(`${depIndex}-${externalRepo.name}@${externalRepo.version}`);
    completeBom.dependencies.push({
      ref,
      dependsOn: [],
    });
    depIndex++;
  }

  const enabledBoms = await Promise.all<BOM>(
    ENABLED_DEPENDENCIES.map(
      (dependency) =>
        new Promise((resolve) => {
          const resolvedDirectory = resolvePath(rootPath, dependency.path);
          console.info(`(Unmanaged) creating bom for: "${dependency.name}"`);
          const proc = spawn("snyk", [
            "sbom",
            `--format=${SBOM_TYPE}`,
            "--unmanaged",
            resolvedDirectory,
          ]);

          let buffer = "";
          let errBuffer = "";
          proc.stdout.on("data", (chunk: Buffer) => {
            buffer += chunk.toString("utf8");
          });
          proc.stderr.on("data", (chunk: Buffer) => {
            errBuffer += chunk.toString("utf8");
          });
          proc.on("close", () => {
            console.info(`(Unmanaged) created bom for: "${dependency.name}"`);
            try {
              resolve(JSON.parse(buffer));
            } catch (e) {
              console.error(`(Unmanaged) Error parsing BOM for: "${dependency.name}"`);
              console.error(e);
              resolve(createEmptyBom());
            }
            if (errBuffer.length) {
              console.error(`(Unmanaged) Snyk SBOM generation warnings for: "${dependency.name}"`);
              console.error(buffer);
              console.error(errBuffer);
            }
          });
        })
    )
  );

  for (const [b, bom] of enabledBoms.entries()) {
    const dep = ENABLED_DEPENDENCIES[b];

    // find the "root dependency" from the "component" in the metadata
    const [, bomRootIndex, bomRoot] = findRoot(bom, dep.name);
    if (!bomRoot || typeof bomRootIndex !== "number") {
      continue;
    }

    // copy the list of items (which is 1) from the bomRoot's dependsOn to the
    // rootNode's dependsOn list
    Array.prototype.push.apply(
      rootDependency.dependsOn,
      (bomRoot.dependsOn || []).map((ref) => `${depIndex}-${ref}`)
    );

    // strip off the bomRoot
    bom.dependencies.splice(bomRootIndex, 1);

    // rename
    if (bom.dependencies?.length) {
      Array.prototype.push.apply(
        completeBom.dependencies,
        bom.dependencies.map((dep) => {
          return { ...dep, ref: `${depIndex}-${dep.ref}` };
        })
      );
    }
    if (bom.components?.length) {
      Array.prototype.push.apply(
        completeBom.components,
        bom.components.map((comp) => {
          return { ...comp, "bom-ref": `${depIndex}-${comp["bom-ref"]}` };
        })
      );
    }
    depIndex++;
  }

  // programmatically add the disabled deps, which don't have boms generated by snyk
  for (const dep of DISABLED_DEPENDENCIES) {
    const ref = `${depIndex}-${dep.name}@${dep.version}`;

    // copy the list of items (which is 1) from the bomRoot's dependsOn to the
    // rootNode's dependsOn list
    rootDependency.dependsOn.push(ref);

    // rename
    completeBom.dependencies.push({ ref, dependsOn: [] });
    completeBom.components.push({ name: dep.name, "bom-ref": ref, type: "library" });
    depIndex++;
  }

  console.log("writing combined SBOM file");
  const outputPath = resolvePath(__dirname, "../SBOM.json");
  writeFileSync(outputPath, JSON.stringify(completeBom, null, 2));

  console.log(`file written to "${outputPath}"`);

  process.exit(0);
})();
