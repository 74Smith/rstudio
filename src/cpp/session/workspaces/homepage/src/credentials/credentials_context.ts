import { createContext } from "react"
import { AWS } from "./aws"
import { Databricks } from "./databricks"
import { Snowflake } from "./snowflake"
import { ApiClient } from "@/lib/api"

const apiClient = new ApiClient()

export interface Credentials {
  aws: AWS
  databricks: Databricks
  snowflake: Snowflake
}

export const CredentialsContext = createContext<Credentials>({
  aws: new AWS(apiClient),
  databricks: new Databricks(apiClient),
  snowflake: new Snowflake(apiClient)
})
