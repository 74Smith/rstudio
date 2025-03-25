/// <reference types="vitest" />

import { defineConfig } from "vite"
import react from "@vitejs/plugin-react-swc"
import tailwindcss from "@tailwindcss/vite"
import path from "path"

// https://vite.dev/config/
export default defineConfig({
  plugins: [react(), tailwindcss()],
  test: {
    globals: true,
    environment: "jsdom"
  },
  resolve: {
    alias: {
      "@": path.resolve(__dirname, "./src")
    }
  },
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
})
