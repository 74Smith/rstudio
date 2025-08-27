/// <reference types="vitest" />

import { createEnv } from "@t3-oss/env-core"
import tailwindcss from "@tailwindcss/vite"
import { tanstackRouter } from "@tanstack/router-plugin/vite"
import react from "@vitejs/plugin-react-swc"
import path from "path"
import { defineConfig, loadEnv } from "vite"
import { envOptions } from "./src/env.config"

// https://vite.dev/config/
export default defineConfig(({ mode }) => {
  // https://github.com/t3-oss/t3-env/issues/87#issuecomment-1608857416
  // Load t3-env to validate the environment variables before builds.
  const vars = loadEnv(mode, process.cwd(), "PUBLIC_")
  createEnv({ ...envOptions, runtimeEnv: vars })

  return {
    plugins: [tanstackRouter({ target: "react", autoCodeSplitting: true }), react(), tailwindcss()],
    test: {
      globals: true,
      environment: "jsdom"
    },
    resolve: {
      alias: {
        "@": path.resolve(__dirname, "./src")
      }
    },
    envPrefix: "PUBLIC_",
    server: {
      host: "0.0.0.0",
      port: 3030,
      proxy: {
        // proxy api requests to the go server running on 3031
        // do not rewrite the path, just change the origin
        "/api": {
          target: "http://0.0.0.0:3031",
          changeOrigin: true
        }
      }
    }
  }
})
