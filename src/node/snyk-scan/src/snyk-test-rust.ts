import { resolve as resolvePath } from "path";
import toml from "toml";
import fs from "fs";
import path from "path";

import { MANAGED_PROJECTS } from "./managed-projects";
import { SNYK_API_VERSION, rootPath } from "./preflight";

export type CargoProject = {
  package: {
    name: string;
    version: string;
    edition: string;
  };
  lib?: {
    name: string;
  };
  dependencies?: {
    [key: string]: string | { version: string };
  };
  devDependencies?: {
    [key: string]: string | { version: string };
  };
  buildDependencies?: {
    [key: string]: string | { version: string };
  };
};

const TOKEN = process.env.SNYK_TOKEN;
if (!TOKEN) {
  throw new Error("SNYK_TOKEN not found");
}
const ORG_ID = process.env.SNYK_ORG_ID;
if (!ORG_ID) {
  throw new Error("SNYK_ORG_ID not found");
}

// For rust/cargo projects, we must read the Cargo.toml file to collect all the dependencies, then
// use the Snyk API to test them. This is because the snyk cli does not support cargo projects at this time.
(async () => {
  const results = await Promise.all<ReturnType<JSON["parse"]>>(
    MANAGED_PROJECTS.map(
      (project) =>
        new Promise(async (resolve) => {
          if (!project.path.includes("src/rust")) {
            return resolve({ ok: true, project: project.name, message: "Not a rust project" });
          }
          const resolvedPackageDirectory = resolvePath(rootPath, project.path);
          const cargoToml = fs.readFileSync(
            path.join(resolvedPackageDirectory, "Cargo.toml"),
            "utf8"
          );
          const parsed = toml.parse(cargoToml) as CargoProject;
          const params = new URLSearchParams({
            version: SNYK_API_VERSION,
          });
          if (parsed.dependencies) {
            const deps = parsed.dependencies;
            const results =
              Object.keys(parsed.dependencies).map(async (dep) => {
                var version = deps[dep];
                if (typeof version === "object") {
                  version = version.version;
                }
                const purl = encodeURIComponent(`pkg:cargo/${dep}@${version}`);
                const response = await fetch(
                  `https://api.snyk.io/rest/orgs/${ORG_ID}/packages/${purl}/issues?${params.toString()}`,
                  {
                    headers: {
                      "Content-Type": "application/json",
                      Authorization: `token ${TOKEN}`,
                    },
                  }
                );
                if (response.status !== 200) {
                  return { ok: false, message: response.statusText };
                } else {
                return response.json();
                }
              });
            const resolvedResults = await Promise.all(results);
            resolve({ ok: true, project: project.name, results: resolvedResults });
          } else {
            resolve({ ok: false, project: project.name, message: "no dependencies found" });
          }
        })
    )
  );

  // print results as json
  console.log(JSON.stringify(results, null, 2));

})();
