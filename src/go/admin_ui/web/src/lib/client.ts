import { ConfigClient } from "@/config_workarea/config_client"
import { DataStore } from "./store"
import { StoreApi } from "zustand"

export class Client {
  configClient: ConfigClient

  constructor(store: StoreApi<DataStore>) {
    this.configClient = new ConfigClient(store)
  }
}
