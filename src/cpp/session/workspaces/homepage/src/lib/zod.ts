import { z } from "zod"

export const timestampOrIso8601ToNumber = z.union([z.string(), z.number()]).transform((value, ctx) => {
  if (typeof value === "string") {
    const date = new Date(value)
    if (isNaN(date.getTime())) {
      ctx.addIssue({
        code: z.ZodIssueCode.custom,
        message: "Not a valid date"
      })
      return z.NEVER
    }
    return date.getTime()
  }
  return value
})
