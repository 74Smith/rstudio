import { createContext } from "react"
import { AWS } from "./aws"
import { Databricks } from "./databricks"
import { Snowflake } from "./snowflake"
import { CustomOAuth } from "./custom_oauth"
import { ApiClient } from "@/lib/api"

const apiClient = new ApiClient()

export interface Credentials {
  aws: AWS
  databricks: Databricks
  snowflake: Snowflake
  customOAuth: CustomOAuth
}

export const CredentialsContext = createContext<Credentials>({
  aws: new AWS(apiClient),
  databricks: new Databricks(apiClient),
  snowflake: new Snowflake(apiClient),
  customOAuth: new CustomOAuth(apiClient)
})
