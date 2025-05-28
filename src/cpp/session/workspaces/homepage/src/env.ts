// src/env.mjs
import { createEnv } from "@t3-oss/env-core"
import { envOptions } from "../env.config"

export const env = createEnv({
  ...envOptions,
  runtimeEnv: import.meta.env
})
