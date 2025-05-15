/**
 * @see https://prettier.io/docs/configuration
 * @type {import("prettier").Config}
 */
const config = {
  plugins: ["prettier-plugin-tailwindcss"],
  tailwindStylesheet: "./src/index.css",
  tailwindFunctions: ["clsx"],
  trailingComma: "none",
  tabWidth: 2,
  printWidth: 120,
  semi: false,
  singleQuote: false
}

export default config
