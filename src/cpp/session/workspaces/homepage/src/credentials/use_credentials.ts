import { useContext } from "react"
import { CredentialsContext } from "./credentials_context"

export function useCredentials() {
  return useContext(CredentialsContext)
}
