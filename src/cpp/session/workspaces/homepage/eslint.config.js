import js from "@eslint/js"
import globals from "globals"
import reactHooks from "eslint-plugin-react-hooks"
import reactRefresh from "eslint-plugin-react-refresh"
import tseslint from "typescript-eslint"
import checkFile from "eslint-plugin-check-file"
import importPlugin from "eslint-plugin-import"

export default tseslint.config(
  { ignores: ["dist"] }, // generated folder
  { ignores: ["coverage"] }, // generated folder
  { ignores: ["public/mockServiceWorker.js"] }, // generated file
  {
    extends: [...tseslint.configs.strictTypeChecked, ...tseslint.configs.stylisticTypeChecked],
    files: ["src/**/*.{ts,tsx}", "vite.config.ts"],
    languageOptions: {
      ecmaVersion: 2020,
      globals: globals.browser,
      parserOptions: {
        project: ["./tsconfig.node.json", "./tsconfig.app.json"],
        tsconfigRootDir: import.meta.dirname
      }
    },
    plugins: {
      "react-hooks": reactHooks,
      "react-refresh": reactRefresh,
      "check-file": checkFile,
      import: importPlugin
    },
    rules: {
      ...reactHooks.configs.recommended.rules,
      "react-refresh/only-export-components": ["warn", { allowConstantExport: true }],
      // https://typescript-eslint.io/rules/require-await/
      "require-await": "off",
      "no-floating-promises": "off",
      "@typescript-eslint/require-await": "off",
      "@typescript-eslint/no-floating-promises": "off",
      // https://typescript-eslint.io/rules/no-unused-vars/
      "@typescript-eslint/no-unused-vars": [
        "error",
        {
          args: "all",
          argsIgnorePattern: "^_",
          caughtErrors: "all",
          caughtErrorsIgnorePattern: "^_",
          destructuredArrayIgnorePattern: "^_",
          varsIgnorePattern: "^_",
          ignoreRestSiblings: true
        }
      ],
      "@typescript-eslint/no-confusing-void-expression": "off",
      "@typescript-eslint/no-misused-promises": "off",
      // snake_case for filenames
      "check-file/filename-naming-convention": [
        "error",
        {
          // Ignore _root.tsx and vite-env.d.ts
          "**/!(__root.tsx|vite-env.d.ts)*.{jsx,tsx,ts,js}": "SNAKE_CASE"
        },
        { ignoreMiddleExtensions: true }
      ],
      // snake_case for folders
      "check-file/folder-naming-convention": [
        "error",
        {
          "**": "SNAKE_CASE"
        }
      ],
      "import/order": "warn"
    }
  }
)
