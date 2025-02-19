import { type Config, type SectionSchema } from "@/lib/api"
import { Deferred } from "@/lib/deferred"
import { Evt } from "@/lib/evt"

interface ConfigViewState {
  selectedSection: string
}

function createConfigViewState(): ConfigViewState {
  return {
    selectedSection: ""
  }
}

interface ConfigClientEvents {
  error: (error: Error) => void
  init: () => void
}

export class ConfigClient extends Evt<ConfigClientEvents> {
  schema = new Deferred<SectionSchema>()
  values = new Deferred<Config>()

  // used for preserving user's view state in local or session storage
  // keeps track of various user view choices
  viewState = createConfigViewState()

  async init() {
    // TODO: fetch schema and values
    this.fire("init")
  }

  async fetchSchema() {}

  async fecthValues() {}
}
