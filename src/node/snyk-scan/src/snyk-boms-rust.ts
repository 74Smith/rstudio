import { execSync, spawnSync, type SpawnSyncReturns } from "child_process";
import { resolve as resolvePath } from "path";
import { rootPath, checkForCargo } from "./preflight";
import { existsSync, readFileSync, rmSync } from "fs";
import type { Project } from "./managed-projects";

let sbomInstalled = false;

async function installCargoSbom() {
  if (sbomInstalled) {
    return;
  }
  await checkForCargo();

  try {
    execSync("cargo install cargo-cyclonedx");
    console.log("Installed cargo-cyclonedx");

    const version = execSync("cargo cyclonedx --version", { encoding: "utf8" });
    console.log(`cargo-cyclonedx version: ${version}`);
    sbomInstalled = true;
  } catch (error) {
    console.error("Failed to install cargo-cyclonedx");
    console.error(error);
    process.exit(1);
  }
}

export async function createCargoSbom(project: Project) {
  await installCargoSbom();
  const { path, name } = project;
  const resolved = resolvePath(rootPath, path);

  console.info(`creating bom for: "${name}"`);

  const outputPath = `${resolved}/sbom.json`;

  let proc: SpawnSyncReturns<string> | null = null;
  try {
    proc = spawnSync(
      "cargo",
      [
        "cyclonedx",
        "--manifest-path",
        `${resolved}/Cargo.toml`,
        "-f",
        "json",
        "--spec-version",
        "1.4",
        "--top-level",
        "--override-filename",
        "sbom",
      ],
      { encoding: "utf8" }
    );
    if (existsSync(outputPath)) {
      console.log(`created bom for: "${path}" at "${outputPath}"`);
    } else {
      throw new Error(`File not created at ${outputPath}`);
    }
    const result = readFileSync(outputPath, { encoding: "utf8" });
    const parsed = JSON.parse(result);
    // strip out the metadata timestamp because it's invalid
    delete parsed.metadata.timestamp;

    return parsed;
  } catch (error) {
    console.error(`Failed to create bom for: "${name}"`);
    console.error(error);
    if (proc) {
      console.error("stdout:", proc.stdout);
      console.error("stderr:", proc.stderr);
    }
  } finally {
    if (existsSync(outputPath)) {
      rmSync(outputPath);
    }
  }
}
