/// <reference types="vitest" />

import path from "path"
import { createEnv } from "@t3-oss/env-core"
import tailwindcss from "@tailwindcss/vite"
import { tanstackRouter } from "@tanstack/router-plugin/vite"
import react from "@vitejs/plugin-react-swc"
import { defineConfig, loadEnv } from "vite"
import { coverageConfigDefaults } from "vitest/config"
import { envOptions } from "./env.config"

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
      environment: "jsdom",
      coverage: {
        provider: "v8",
        exclude: [
          "env.config.ts",
          "playwright.config.ts",
          "**/*.test.ts?(x)", // Unit tests
          "**/*.stories.ts?(x)", // Storybook
          "**/*.pwtest.ts?(x)", // Playwright
          "**/*.page.ts?(x)", // Playwright
          ...coverageConfigDefaults.exclude
        ]
      },
      setupFiles: ["src/test/setup.ts"],
      chaiConfig: {
        truncateThreshold: 100 // raise truncation limit for test.each formatting
      }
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
        // TODO: remove this when endpoint exists
        "/api/server/oauth_integrations": {
          // If you want to use workbench for development, use this target:
          // target: "http://0.0.0.0:8787/",
          target: "http://0.0.0.0:3041/oauth_integrations",
          changeOrigin: true,
          rewrite: (path) => path.replace(/^\/api\/server\/oauth_integrations/, "")
        },
        "/api/server": {
          // If you want to use workbench for development, use this target:
          target: "http://0.0.0.0:8787/",
          // target: "http://0.0.0.0:3041/",
          changeOrigin: true,
          rewrite: (path) => path.replace(/^\/api\/server/, "")
        },
        "/api/launcher": {
          // If you want to use workbench for development, use this target:
          target: "http://0.0.0.0:8787/",
          // target: "http://0.0.0.0:3041/",
          changeOrigin: true,
          rewrite: (path) => path.replace(/^\/api\/launcher/, "/job_launcher_rpc")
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
