/// <reference types="vitest" />

import { envOptions } from "./env.config"
import path from "path"
import { defineConfig, loadEnv } from "vite"
import tailwindcss from "@tailwindcss/vite"
import react from "@vitejs/plugin-react-swc"
import { createEnv } from "@t3-oss/env-core"
import { TanStackRouterVite } from "@tanstack/router-plugin/vite"

// https://vite.dev/config/
export default defineConfig(({ mode }) => {
  // https://github.com/t3-oss/t3-env/issues/87#issuecomment-1608857416
  // Load t3-env to validate the environment variables before builds.
  const vars = loadEnv(mode, process.cwd(), "PUBLIC_")
  createEnv({ ...envOptions, runtimeEnv: vars })

  return {
    plugins: [TanStackRouterVite({ target: "react", autoCodeSplitting: true }), react(), tailwindcss()],
    test: {
      globals: true,
      environment: "jsdom",
      coverage: {
        provider: "v8"
      },
      setupFiles: ["src/test/setup.ts"]
    },
    resolve: {
      alias: {
        "@": path.resolve(__dirname, "./src")
      }
    },
    envPrefix: "PUBLIC_",
    server: {
      host: "0.0.0.0",
      port: 3040,
      proxy: {
        "/api/creds": {
          // If you want to use workbench for development, use this target:
          target: "http://0.0.0.0:8787/",
          // target: "http://0.0.0.0:3041/",
          changeOrigin: true,
          rewrite: (path) => path.replace(/^\/api\/creds/, "")
        },
        "/api/get_info": {
          // If you want to use workbench for development, use this target:
          target: "http://0.0.0.0:8787/",
          // target: "http://0.0.0.0:3041/",
          changeOrigin: true,
          rewrite: () => {
            return `/job_launcher_rpc/get_info`
          }
        },
        "/api/launch_session": {
          // If you want to use workbench for development, use this target:
          target: "http://0.0.0.0:8787/",
          // target: "http://0.0.0.0:3041/",
          changeOrigin: true,
          rewrite: () => {
            return `/job_launcher_rpc/launch_session`
          }
        },
        "/api": {
          // If you want to use workbench for development, use this target:
          target: "http://0.0.0.0:8787/s/57ea13c286bd33c286bd3/workspaces/",
          // target: "http://0.0.0.0:3041/",
          changeOrigin: true,
          rewrite: (path) => path.replace(/^\/api/, "")
        }
      }
    }
  }
})
