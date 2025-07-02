import { z } from "zod"

export const envOptions = {
  /*
   * Serverside Environment variables, not available on the client.
   * Will throw if you access these variables on the client.
   */
  server: {},
  /*
   * Environment variables available on the client (and server).
   *
   * 💡 You'll get type errors if these are not prefixed with PUBLIC_.
   */
  clientPrefix: "PUBLIC_",
  client: {
    PUBLIC_AUTH_SIGN_IN_PATH: z.string().min(1),
    PUBLIC_CSRF_TOKEN: z.string().optional(),
    PUBLIC_WORKSPACES_API_PATH_PREFIX: z.string().min(1),
    PUBLIC_LAUNCHER_API_PATH_PREFIX: z.string().min(1),
    PUBLIC_SERVER_API_PATH_PREFIX: z.string().min(1),
    PUBLIC_MAX_JOB_OUTPUT_SIZE: z.preprocess(Number, z.number().min(1000))
  }
}
