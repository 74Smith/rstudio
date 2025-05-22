# Workbench Homepage

This folder contains code for the RStudio Workbench Homepage.

## Getting Started

From this folder, you can run:

```sh
npm install
```

## 🚀 Scripts

| Command             | Action                                      |
| :------------------ | :------------------------------------------ |
| `npm install`       | Installs dependencies                       |
| `npm run dev`       | Run the app in development mode             |
| `npm run storybook` | Run storybook in development mode           |
| `npm run build`     | Build the project to .dist directory        |
| `npm run check`     | Run all checks (format, lint, types, tests) |
| `npm run clean`     | Clean build artifacts and cache             |
| `npm run fix`       | Auto-fix formatting and linting issues      |
| `bun run format`    | Check code format with Prettier             |
| `bun run lint`      | Check code style with ESLint                |
| `bun run outdated`  | Interactive update of dependencies          |
| `bun run typecheck` | Check TypeScript types                      |

## Developer Experience

This project is configured with a formatter (prettier), linter (eslint), and type checking (tsc). Our philosophy is to use the most strict recommended rules and only disable rules with careful consideration. These tools provide safeguards, but also consistency which allows for easier onboarding to the project.

```sh
npm run check
```

## Environment Variables

Environment variables are managed via [vite](https://vite.dev/guide/env-and-mode). The env prefix has been modified to `PUBLIC_` so as to not tie us to any one particular technology.

Additional env variable preprocessing is performed via [t3-env](https://env.t3.gg/). This preprocessor is used by the dev server and at build-time to ensure that env variables conform to their expected types. In this manner, we can guarantee that they are set and coerced to their expected type. See `env.config.ts` for the current schema. Instead of using `import.meta.env.PUBLIC_FOO` We should read all env variables via the `@/env` import

```ts
import { env } from "@/env"

console.log(env.PUBLIC_FOO)
```

## Testing

We use vitest as our testing framework, testing-library for react components and hooks, storybook for ui development and creating test cases, and playwright component tests for said test cases.

```sh
npm run test
```

### Run Playwright Component Tests

```sh
npm run test:components
```

> To debug in headed mode

```sh
npm run test:components:debug
```

### Run Storybook Play function tests

```sh
npm run test:storybook:components
```

## Http Mocking

We use msw for mocking http requests. In general, we should mock all http requests in both the dev and test environments. We see msw in 3 distinct contexts:

1. vitest: setup in `src/test/setup.ts`. This allows for mocking at run-time in tests.
2. storybook: `msw-storybook-addon` as a service worker. This allows for mocking at runtime in the browser when interacting with storybook.
3. mock dev server: `npm run mock-server`. This allows for hitting a mock API server in the dev environment. The default implementation will be a happy path.

## UI Components

We use tailwind and shadcn/ui as the foundation for our UI component library.

## State

Application state is managed using two libraries: Zustand for synchronous (or internal) state and TanStack Query for asynchronous (or external) state. Both libraries provide reactive data stores. TanStack Query goes one step further as it must provide additional decorators for managing initial, loading, loaded, and error states for its data.

## Routing

Client-side routing is performed using TanStack Router. While the routing requirements for this project are relatively simple, TanStack Router is valuable for its 100% inferred TypeScript support and typesafe navigation.

## Storybook

We use [Storybook](https://storybook.js.org/) for development and testing our React components.

```sh
npm run storybook
```

## Authentication

It is assumed that the user is authenticated if the application is being served. However, the application must make at least one call to the API to bootstrap itself. If the user is not authenticated, the API will return a redirect to the sign-in page or return a 403 forbidden error.

The API may require CSRF tokens. These are injected into the HTML by the webserver when the application is first served.

## Reverse Proxy with a Different Base URL

Some customers deploy this project at a path such as `/workbench`.

## Ports

| Port   | Application           |
| :----- | :-------------------- |
| `3040` | Vite Dev Server       |
| `3041` | Mock API Server       |
| `3042` | Storybook             |
| `3043` | Storybook test server |
| `8787` | Legacy workbench      |
