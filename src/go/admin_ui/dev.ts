import { spawn, exec, type ChildProcessWithoutNullStreams } from "node:child_process";
import path from "node:path";
import { promises as fs } from "node:fs";
import { fileURLToPath } from "node:url";

// using modules; polyfill this for __dirname
const __dirname = path.dirname(fileURLToPath(import.meta.url));

// why
process.env.FORCE_COLOR = "1";

const esc = "\x1b";
const colors: Record<string, (str: string) => string> = {
  reset: (str: string) => `${str}${esc}[0m`,
  m: (str: string) => `${esc}[35m${str}${esc}[0m`,
  c: (str: string) => `${esc}[36m${str}${esc}[0m`,
};

const printLines = (
  source: string,
  data: string,
  color: (typeof colors)[string],
  type: "stdout" | "stderr"
) => {
  const lines = data.toString().split("\n");
  const out = type === "stdout" ? console.log : console.error;
  for (const line of lines) {
    if (line.trim().length > 0) {
      out(`${color(`[${source}]:`)} ${line}`);
    }
  }
};

await new Promise<void>((resolve, reject) => {
  exec("go version", (err, stdout, stderr) => {
    if (err) {
      console.error(err);
      reject(err);
      return;
    }

    console.log(stdout);
    console.log(stderr);
    resolve();
  });
});

const rebuild = async () => {
  await new Promise<void>((resolve, reject) => {
    exec(
      "go build -tags=dev",
      {
        cwd: path.resolve(__dirname, "./"),
      },
      (err, stdout, stderr) => {
        if (err) {
          printLines("go", "build failed", colors.m, "stderr");
          console.error(err);
          reject(err);
          return;
        }

        printLines("go", "rebuilt server", colors.m, "stdout");
        printLines("go", stdout, colors.m, "stdout");
        printLines("go", stderr, colors.m, "stderr");
        resolve();
      }
    );
  });
};

await rebuild();

let server: ChildProcessWithoutNullStreams;

const replaceConfigs = async () => {
  const testConfigDir = path.resolve(__dirname, "./test_config");
  const bakDir = path.resolve(testConfigDir, "bak");

  await fs.mkdir(bakDir, { recursive: true });

  const files = await fs.readdir(bakDir);
  for (const fileName of files) {
    const fullPath = path.resolve(bakDir, fileName);
    const file = await fs.stat(fullPath);
    if (file.isDirectory()) {
      continue;
    }
    await fs.copyFile(fullPath, path.resolve(testConfigDir, fileName));
  }
};

const startServer = async () => {
  if (server && !server.killed) {
    server.kill("SIGINT");
  }

  const testConfigDir = path.resolve(__dirname, "./test_config");
  await fs.mkdir(testConfigDir, { recursive: true });

  await replaceConfigs();

  server = spawn("./admin_ui", {
    cwd: path.resolve(__dirname, "./"),
    env: {
      ...process.env,
      RSTUDIO_CONFIG_DIR: testConfigDir,
    },
    stdio: "pipe",
  });

  server.stdout.on("data", (data) => {
    printLines("go", data.toString(), colors.m, "stdout");
  });

  server.stderr.on("data", (data) => {
    printLines("go", data.toString(), colors.m, "stderr");
  });

  server.on("exit", (code, signal) => {
    printLines("go", `server exit, ${code}, ${signal}`, colors.m, "stdout");
  });
};

startServer();

const vite = spawn("npm", ["run", "dev"], {
  cwd: path.resolve(__dirname, "./web"),
  stdio: ["inherit", "pipe", "pipe"],
});

vite.stdout.on("data", async (data) => {
  process.stdout.write(data);
  if (data.toString().includes("server restarted")) {
    if (server) {
      server.kill("SIGINT");
    }
    await rebuild();
    startServer();
  }
});

vite.stderr.on("data", (data) => {
  process.stderr.write(data);
});

vite.on("exit", (code) => {
  if (server) {
    server.kill("SIGINT");
  }
  printLines("vite", `vite exit, ${code}`, colors.c, "stdout");
  process.exit(code ?? 0);
});
