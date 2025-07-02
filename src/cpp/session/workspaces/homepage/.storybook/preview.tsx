import React from "react"
import { withThemeByClassName } from "@storybook/addon-themes"
import type { Preview } from "@storybook/react"
import { initialize, mswLoader } from "msw-storybook-addon"
import { QueryClientProvider, QueryClient } from "@tanstack/react-query"

import "../src/index.css"
import { RouterDecorator } from "./router_decorator"
import { createProjectsTableStore } from "../src/components/projects/projects_table_store"
import { ProjectsTableStoreContext } from "../src/components/projects/projects_table_store_provider"

/*
 * Initializes MSW
 * See https://github.com/mswjs/msw-storybook-addon#configuring-msw
 * to learn how to customize it
 */
initialize()

const preview: Preview = {
  loaders: [mswLoader],
  parameters: {
    controls: {
      matchers: {
        color: /(background|color)$/i,
        date: /Date$/i
      }
    }
  },
  decorators: [
    withThemeByClassName({
      themes: {
        system: "system",
        light: "light",
        dark: "dark"
      },
      defaultTheme: "system"
    }),
    (Story) => {
      const client = new QueryClient({ defaultOptions: { queries: { retry: false } } })
      const store = createProjectsTableStore()
      return (
        <ProjectsTableStoreContext.Provider value={store}>
          <QueryClientProvider client={client}>
            <Story />
          </QueryClientProvider>
        </ProjectsTableStoreContext.Provider>
      )
    },
    RouterDecorator
  ]
}

export default preview
