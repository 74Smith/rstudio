import { resolve as resolvePath } from "path";
import { existsSync, readFileSync } from "fs";
import { exec } from "child_process";

import { UNMANAGED_DEPENDENCIES } from "./unmanaged-dependencies";
import { Component, CycloneDXSoftwareBillOfMaterialsStandard, Dependency } from "./bom.schema";

export const rootPath = resolvePath(__dirname, "../../../../");
export const SNYK_TOKEN = "SNYK_TOKEN";
export const SNYK_ORG_ID = "SNYK_ORG_ID";
export const SBOM_TYPE = "cyclonedx1.4+json";
export const SNYK_API_VERSION = "2023-11-06";

export type BOM = CycloneDXSoftwareBillOfMaterialsStandard &
  Required<
    Pick<CycloneDXSoftwareBillOfMaterialsStandard, "dependencies" | "components" | "metadata">
  >;

export type DefaultBOM = BOM & { metadata: { component: Required<Pick<Component, "bom-ref">> } };

export function workbenchVersion() {
  return readFileSync(resolvePath(rootPath, "version/CALENDAR_VERSION"), {
    encoding: "utf8",
  }).replace(/\n/, "");
}

export function findRoot(bom: BOM, forDep: string): [] | [string, number, Dependency] {
  // find the "root dependency" from the "component" in the metadata
  // the bom-ref from that component will go into the root node's "dependsOn" list
  const bomRootName = bom.metadata?.component?.["bom-ref"] || "";
  if (!bomRootName) {
    console.error(`skipping bom for "${forDep}" because it has no "component" metadata`);
    return [];
  }

  const bomRootIndex = bom.dependencies.findIndex((bomDep) => bomDep.ref === bomRootName);
  if (bomRootIndex === -1) {
    console.error(`skipping bom for "${forDep}" because BOM root was not found`);
    return [];
  }

  const bomRoot = bom.dependencies[bomRootIndex];
  return [bomRootName, bomRootIndex, bomRoot];
}

export function createEmptyBom(): DefaultBOM {
  const calendarVersion = workbenchVersion();
  return {
    $schema: "http://cyclonedx.org/schema/bom-1.4.schema.json",
    bomFormat: "CycloneDX",
    specVersion: "1.4",
    version: 1,
    metadata: {
      timestamp: new Date().toISOString(),
      tools: [
        {
          vendor: "Snyk",
          name: "Snyk Open Source",
        },
      ],
      component: {
        "bom-ref": `1-posit-workbench@${calendarVersion}`,
        type: "application",
        name: "workbench",
        version: calendarVersion,
      },
    },
    components: [],
    dependencies: [],
  };
}

if (!existsSync(rootPath)) {
  console.error("Could not locate root path");
  process.exit(1);
}

// check for the auth environment variable
if (!process.env[SNYK_TOKEN]) {
  console.error(
    `"${SNYK_TOKEN}" environment variable must be defined (not empty) or passed to this process`,
  );
  process.exit(1);
}

let attemptAllDependencies = false;
if (process.env["ATTEMPT_ALL_UNMANAGED"]) {
  console.info("attempting all unmanaged dependencies");
  attemptAllDependencies = !!process.env["ATTEMPT_ALL_UNMANAGED"];
}

export const FILTERED_DEPENDENCIES = attemptAllDependencies
  ? UNMANAGED_DEPENDENCIES
  : UNMANAGED_DEPENDENCIES.filter((dependency) => !dependency.disabled);

export async function checkForSnyk() {
  // check for the snyk tool
  try {
    const version = await new Promise((resolve, reject) => {
      exec("snyk version", (err, stdout) => {
        if (err) {
          reject(err);
          return;
        }
        resolve(stdout);
      });
    });
    console.log(`Snyk version: ${version}`);
  } catch (err) {
    console.log(err);
    process.exit(1);
  }
}

export async function checkForCargo() {
  try {
    const version = await new Promise((resolve, reject) => {
      exec("cargo --version", (err, stdout) => {
        if (err) {
          reject(err);
          return;
        }
        resolve(stdout);
      });
    });
    console.log(`Cargo version: ${version}`);
  } catch (err) {
    console.log(err);
    console.log("rust + cargo is required for cargo sbom generation");
    process.exit(1);
  }
}
