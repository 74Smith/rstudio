import { z } from "zod"

export interface Model {
  username: string

  // Footer
  debug_build: boolean
  copyright_year: string
  commit: string
  version: string
  release_name: string
}

export const zodModel = z.object({
  username: z.string(),

  copyright_year: z.string(),
  debug_build: z.boolean(),
  commit: z.string(),
  version: z.string(),
  release_name: z.string()
})
