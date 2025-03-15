import { ConfigClient } from "@/config_workarea/config_client"
import { DataStore } from "./store"
import { StoreApi } from "zustand"
import { ApiClient } from "./api"

export class Client {
  configClient: ConfigClient

  constructor(apiClient: ApiClient, store: StoreApi<DataStore>) {
    this.configClient = new ConfigClient(apiClient, store)
  }
}
