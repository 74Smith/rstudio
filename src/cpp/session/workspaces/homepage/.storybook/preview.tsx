import { withThemeByClassName } from "@storybook/addon-themes"
import type { Preview } from "@storybook/react"
import { initialize, mswLoader } from "msw-storybook-addon"
import { QueryClientProvider, QueryClient } from "@tanstack/react-query"

import "../src/index.css"
import { RouterDecorator } from "./router_decorator"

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
      return (
        <QueryClientProvider client={client}>
          <Story />
        </QueryClientProvider>
      )
    },
    RouterDecorator
  ]
}

export default preview
