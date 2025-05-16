import "./app.css"

// Import the generated route tree
import { createRouteMask, createRouter, Navigate, RouterProvider } from "@tanstack/react-router"
import { routeTree } from "./routeTree.gen"
import { ThemeProvider } from "@/lib/theme/theme_provider"
import { QueryClient, QueryClientProvider } from "@tanstack/react-query"
import { ApiClientProvider } from "./lib/api/api_client_provider"

// Create a new router instance
const queryClient = new QueryClient()
const router = createRouter({
  routeTree,
  defaultNotFoundComponent: () => {
    return <Navigate to="/" />
  },
  context: {
    queryClient
  },
  routeMasks: [
    createRouteMask({
      routeTree,
      from: "/jobs",
      to: "/"
    }),
    createRouteMask({
      routeTree,
      from: "/settings",
      to: "/"
    })
  ]
})

// Register the router instance for type safety
declare module "@tanstack/react-router" {
  interface Register {
    router: typeof router
  }
}

function App() {
  return (
    <ThemeProvider>
      <QueryClientProvider client={queryClient}>
        <ApiClientProvider>
          <RouterProvider router={router} />
        </ApiClientProvider>
      </QueryClientProvider>
    </ThemeProvider>
  )
}

export default App
