import "./App.css"
import { createRouter, Navigate, RouterProvider } from "@tanstack/react-router"
import { routeTree } from "./routeTree.gen"
import { ClientProvider } from "./client_provider"

import { QueryClient, QueryClientProvider } from "@tanstack/react-query"
import { env } from "./env"

const queryClient = new QueryClient()

const router = createRouter({
  routeTree,
  basepath: env.PUBLIC_ADMIN_UI_PATH_PREFIX,
  defaultNotFoundComponent: () => {
    return <Navigate to="/" />
  },
  context: {
    queryClient
  }
})

// Register the router instance for type safety
declare module "@tanstack/react-router" {
  interface Register {
    router: typeof router
  }
}

export function App() {
  return (
    <QueryClientProvider client={queryClient}>
      <ClientProvider>
        <RouterProvider router={router} />
      </ClientProvider>
    </QueryClientProvider>
  )
}
