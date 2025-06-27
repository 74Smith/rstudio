import type { ZodModel } from "@/lib/api/schemas"

export function getUsername(model?: Pick<ZodModel, "userDisplayName" | "username">): string {
  const username = model?.userDisplayName ?? model?.username

  // Fallback to "User" if none or is blank
  if (!username) {
    return "User"
  }

  return username
}
