# Workbench Homepage

This folder contains code for the RStudio Workbench Homepage.

The Phase 1 spec is here: https://positpbc.atlassian.net/wiki/spaces/IDEWB/pages/1593999401/New+Homepage+Experience+-+Phase+1

## Getting Started

From this folder, you can run:

```sh
npm install
```

## 🚀 Scripts

| Command             | Action                                                        |
| :------------------ | :------------------------------------------------------------ |
| `npm install`       | Installs dependencies                                         |
| `npm run dev`       | Run the app in development mode                               |
| `npm run dist`      | Build the app to the `./dist` with env vars set for workbench |
| `npm run storybook` | Run storybook in development mode                             |
| `npm run build`     | Build the project to .dist directory                          |
| `npm run check`     | Run all checks (format, lint, types, tests)                   |
| `npm run clean`     | Clean build artifacts and cache                               |
| `npm run fix`       | Auto-fix formatting and linting issues                        |
| `bun run format`    | Check code format with Prettier                               |
| `bun run lint`      | Check code style with ESLint                                  |
| `bun run outdated`  | Interactive update of dependencies                            |
| `bun run typecheck` | Check TypeScript types                                        |

## Developer Experience

This project is configured with a formatter (prettier, eslint), linter (eslint), and type checking (tsc). Our philosophy is to use the most strict recommended rules and only disable rules with careful consideration. These tools provide safeguards, but also consistency which allows for easier onboarding to the project.

```sh
npm run check
```

Run this to bypass the linter if you're only interested in resolving compilations errors:

```sh
npx tsc -b
```

## Environment Variables

Environment variables are managed via [vite](https://vite.dev/guide/env-and-mode). The env prefix has been modified to `PUBLIC_` so as to not tie us to any one particular technology.

Additional env variable preprocessing is performed via [t3-env](https://env.t3.gg/). This preprocessor is used by the dev server and at build-time to ensure that env variables conform to their expected types. In this manner, we can guarantee that they are set and coerced to their expected type. See `env.config.ts` for the current schema. Instead of using `import.meta.env.PUBLIC_FOO` We should read all env variables via the `@/env` import

```ts
import { env } from "@/env"

console.log(env.PUBLIC_FOO)
```

### CSRF during local development

All server and launcher endpoints require a CSRF value in order to validate requests and return valid data. When developing with `npm run dev,` Create a local env file:

```sh
touch .env.local
```

and set the CSRF token value by copying it from the `meta` element in the `head` of the regularly-served homepage document:

```html
<meta name="rs-csrf-token" content="aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee" />
```

```sh
# .env.local
PUBLIC_CSRF_TOKEN=aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee
```

## In-situ Workbench dist

Workbench is usually served at `localhost:8787` in most development cases, but that may vary.

In order to test directly within workbench and have an easier time working with session navigation, managed credentials, or testing certain proxy behavior, configure workbench to point to your project directory and then run the `dist` npm script. Using this approach is much faster then re-installing all of workbench each time the files change, but still slower than development using the Vite dev server.

For example:

```ini
#rserver.conf

#workspaces-www-path=/home/{user}/Code/rstudio-pro/src/cpp/session/workspaces/www-workspaces/
workspaces-www-path=/workspace/src/cpp/session/workspaces/www-workspaces/
```

This is the correct directory, even if it looks funny. When working in a dev container, which you 100% chance will be, you must use the mounted path of the codebase in `/workspace/...`

`dist` configures the required environment variables for you, but also builds with the source map enabled for easier debugging:

```sh
npm run dist
```

This updates the app as served by workbench. You do not need to restart workbench for changes to take effect, but you do need to refresh the page. The CSRF token will already be embedded. Managed credentials also require this URL to be exact, which makes it possible to test that functionality as well. Any sessions previously started on `localhost:3040` will continue to link to the incorrect URL, so you may want to just quit all existing sessions to avoid dealing with broken session navigation.

## Testing

We use vitest as our testing framework, testing-library for react components and hooks, storybook for UI development and creating test cases, and playwright component tests for said test cases.

```sh
npm run test
```

### Run Playwright Component Tests

```sh
npm run test:components
```

To debug in headed mode

```sh
npm run test:components:debug
```

### Run Storybook Play function tests

```sh
npm run test:storybook:components
```

## Http Mocking

We use msw for mocking http requests. In general, we should mock all http requests in both the dev and test environments, but we don't. We see msw in 3 distinct contexts:

1. vitest: setup in `src/test/setup.ts`. This allows for mocking at run-time in tests.
2. storybook: `msw-storybook-addon` as a service worker. This allows for mocking at runtime in the browser when interacting with storybook.
3. mock dev server: `npm run mock-server`. This allows for hitting a mock API server in the dev environment. The default implementation will be a happy path.

## UI Components

We use tailwind and shadcn/ui as the foundation for our UI component library.

## State

Application state is managed using two libraries: Zustand for synchronous (or internal) state and TanStack Query for asynchronous (or external) state. Both libraries provide reactive data stores. TanStack Query goes one step further as it must provide additional decorators for managing initial, loading, loaded, and error states for its data.

User settings are all stored locally, using Zustand's `persist` middleware as required, and managing which properties are persisted in cases where we don't want to save everything.

In the case of column visibility on the projects table, we have a migration case for anyone who happened to be testing the app before we made changes to some of the column names, but in practice that will not apply to regular users.

## Routing

Client-side routing is performed using TanStack Router. While the routing requirements for this project are relatively simple, TanStack Router is valuable for its 100% inferred TypeScript support and typesafe navigation. In order to maintain compatibility with the way the back end has been configured to operate with the legacy homepage, all routes expect for the `job=` and `auditedJob=` routes (search params) are masked.

## Tables

We use TanStack Table to manage the data organization and interfaces for our tables.

## Storybook

We use [Storybook](https://storybook.js.org/) for development and testing our React components.

```sh
npm run storybook
```

## Ports

| Port   | Application               |
| :----- | :------------------------ |
| `3040` | Vite Dev Server           |
| `3041` | Mock API Server           |
| `3042` | Storybook                 |
| `3043` | Storybook test server     |
| `8787` | Standard Workbench server |

## Authentication

It is assumed that the user is authenticated if the application is being served. However, the application must make at least one call to the API to bootstrap itself. If the user is not authenticated, the API will return a redirect to the sign-in page or return a 403 forbidden error.

The API may require CSRF tokens. These are injected into the HTML by the webserver when the application is first served. See [CSRF during local development](#csrf-during-local-development)

## Reverse Proxy with a Different Base URL

Some customers deploy workbench behind a proxy with an extended path like `domain.com/workbench-app/s/21hexchars/workspaces/`, so any requests made to the server must be relative to the base URL that workbench serves. This is `../../../` for workbench server and launcher requests, which is why we configure it like that in the `dist` script and formally in our `CMakeLists.txt` file.

## API Client and TanStack Query

### Making requests

The API Client in `src/lib/api/api_client.ts` is the "low level" entity that handles all requests and parses all responses. It also handles the 401 (logged-out) case whenever it occurs. Any new requests must be implemented through the API client first.

We use helper functions and a constrained list of API endpoints in `src/lib/api/api_client.ts` for this. Any additional usages or requirements to make fetch requests should use the `WORKSPACES()`, `SERVER()`, and `LAUNCHER()` functions to wrap any paths. This also helps avoid problems that can arise due to reverse proxying.

- `WORKSPACES(path)`: for requests that `rworkspaces` handles. The most notable is the model request, but some session management is also performed via `rworkspaces`
- `SERVER(path)`: for requests that go directly to `rserver`. All of the managed credentials requests go through the server
- `LAUNCHER(path)`: for all launcher requests, as the name implies. Launcher configures the launcher UI and serves anything job-related, plus all the streams

API Client is provided via global provider: `src/lib/api/api_client_provider.tsx`

### Queries and Mutations

The interface between the API Client and the React app is TanStack Query, which primarily uses "queries" and "mutations" to update the reactive state of the app. Queries are intended for read-only requests and requests that it makes sense to cache. The model is the foremost example of this, and we rely heavily on the last-loaded, cached value in order to render the app.

Mutations are for making changes to data on demand or executing API requests that should not be cached. Session management like renaming and deleting are considered mutations, and include optimistic display changes to provide immediate feedback to the user. Downloading audit data is also a mutation because the request must always run, even for the same input parameters.

Every request requires consideration for loading and error states. We use the `LoadingSpinner` in general for loading, shown in the relevant trigger or content space, but handling errors is situation-dependent.

### Model Polling

Tanstack has support for retrying and refetch intervals, which we utilize for the model's long-polling behavior. Refetching is used when the current long poll ends successfully with new data, and the next model fetch is automatically started. Retries are used if the model request fails, usually due to a communication error with the workbench server. We check the state of this query with a monitor in order to determine when to show the user a disconnection warning: `src/components/monitors/polling_monitor.tsx`

## Zod

We use zod to safely parse response data from requests made to the server and print console warning when parsing fails. Schemas live in `src/lib/api/schemas.ts`. As necessary, zod transformations are employed to coerce raw data types to more stable or predictable values. This is especially useful for the Code OSS database data, which are a series of JSON stringified objects nested within one another, and must be un-stringified in sequence to save properly to the indexedDB.

For the model in particular, we throw out invalid data, if encountered, to avoid further issues if that invalid data makes it into the rest of the homepage.

# Core Principles and Considerations

This iteration of the homepage builds off of an existing back end, which means we are constrained to it. This has informed the design process and most of our decisions behind the way we process data.

## User experience

The homepage is a starting point for sessions, and at the moment, presents meaningful organization for sessions as they fit into projects. Tables provide a sensible way to interact with the data in the model, but we have superimposed project support onto a system which was not originally project-first. There is very little for the user to actually do on the homepage -- for now -- except view information about jobs and sessions, and use launcher to start or resume existing sessions. Launcher and Managed Credentials are almost their own isolated systems placed within the homepage in support of launching sessions and have nothing to do with jobs or projects from a strict UX perspective.

## Thousands of open connections

With the abuses of long polling and streaming (also long-polling of a sort) that we do, it is important to remember that there is a browser-enforced maximum number of allowed connections **globally, per domain** of 6. With multiple windows open at once, particularly when viewing an active job that is streaming logs and resources, it is extremely easy to exhaust the allowed connections. In normal use, though, when a window goes inactive TanStack Query shuts down any open connections automatically.

This is one of biggest limitations of workbench's "realtime" update strategy.

## Model - Past and present

The model is a monolithic data structure that contains the majority of the information required to display the homepage, from settings to sessions to jobs. `rworkspaces` aggregates data from all over the place and jams it all into the model. The request itself also operates using (optional) long-polling, which takes a timestamp as an argument and either returns immediately or holds the current request open until an update occurs. This is used in place of websockets for "realtime" communication with the front end.

The model does not contain session expiration data which has to be obtained and merged in independently to the rows.

## Streaming

Streaming is employed for job statuses, resource usage, and live logging of job output. As with model polling, each stream consumes an available connection from the browser's limit of 6. Each stream is `transfer-encoding: chunked`, and works by processing bytes as they are received in the pending response, formatted as a JSON message separated by a new line. We make use of TanStack query's streaming functionality, which requires an async generator as a base. The async generator is actually implemented in the API client, and yields an array of zod-parsed messages each time the stream receives more data from the server.

As with the polling connection, stream connections are only active when the browser is active in order to conserve connections. We further constrain the stream to only run when there are active sessions or jobs in the model, as finished jobs and sessions cannot become active again. The homepage keeps both the model long-poll and a global job status stream open at once. This is because the global job status stream can update the current state of the model more often than the model itself receives updates, and we make use of TanStack Query's cache mutations to optimistically make changes to job statuses. We have a dedicated monitor component for the job statuses that controls optimistic cache updates and the model's query invalidation: `src/components/monitors/streaming_job_status_monitor.tsx`

## Projects and sessions

Projects on the homepage are a display-only organization strategy, and there is currently no way to create, modify, or remove projects from the homepage. This means that the project workflow for extension-based (VS Code, Positron) projects are a little overactive because the extension creates projects automatically when opening folders and workspaces.

JupyterLab does not have extension support for projects, so you cannot start JupyterLab sessions under any project.

Because it is important to the identity and mapping of extension-based projects (for now), it is worth mentioning that these projects include a `path` property which points to a folder or a code workspace. Code workspace files `.code-workspace` (which are not directories) are always unique and always count as separate projects.

**`~` is always an invalid path for projects.** However, bear in mind that code workspaces are allowed to be saved in `~` -- `~/my-workspace.code-workspace` -- and may point to `~` if the user would really like to shoot themselves in the foot.

### Project and session mapping

We prepare project and session data from the parsed model via the all-knowing and all-powerful mapping function in `src/components/projects/utils.ts`. The intent is to homogenize the data from the model into more a consistent form to display in the table, and use for sorting. This is particularly important for projects, which require mapping from both shared and local project arrays (and notebooks, but we don't talk about those), and merging to avoid showing duplicated entries in the projects table.

### Project merging

Project merging is a hold-over until we get proper database support, which will eliminate any synchrony or access issues involving the file system. In Phase 1 there was not enough time to implement database support, and the back end does not attempt to merge projects in all possible cases, so this is a measure to reduce confusion and clutter on the front end.

Projects can be created by both RStudio IDE and the Code OSS extension (VS Code, Positron). If these projects are created in the same path, the back end should recognize this and avoid duplication by checking the mapping file here: `~/.local/share/rstudio/projects_settings/project-id-mappings`. There are scenarios where this is not guaranteed, like for shared projects, and as such we merge projects with the same path using this convoluted heuristic we now describe.

Merging projects operates on the `path` property of each project:

- If the path is not seen then create a mapped entry
- If the path matches a mapped entry then merge projects
  - Merging A and B starts by copying B over A, but also makes some specific selections and aggregations
  - Adds to a growing set of original project ids for use with session matching later
  - Picks the oldest of the two creation dates
  - Picks the newest of the two last-used dates
  - Combines the editors list
  - Picks the more recent last editor
  - Considers the project shared if either project is shared
  - Picks the owner from the shared project if either is shared
  - Picks the display name over any default name first
  - Sets not-found to true if and only if both projects are flagged as not found

A hidden list of ids is created to map the source `["Extension", RStudio]` to the target id, so that sessions can be matched up with the correct **merged** project later, otherwise that information would be lost.

### Session to project matching

Sessions started for projects have a populated `project` property which can either point to the `id` or `path` of a project. Sessions started for projects with non-RStudio editors currently do not point to the `id` of the project, but the `path.` Project paths are always unique on the file system, but it requires an extra check when iterating over the list of sessions and finding the projects they map to.

If no project is found for that session, then the session is left floating in the "(no project)" state.

The `projectId` property of the session row is used for grouping sessions by project, including "(no project)" sessions which all have an `undefined` projectId. `projectId` cannot be an empty string `""` or the alias of the homedir `~`.

### Grouping

After processing the data from the model -- deduplicating projects and matching sessions -- we jam everything into a grouped TanStack table. Rows are either `project` or `session`. Session rows are grouped by their `projectId` property. `undefined` counts as a valid `projectId`, which we label as "(no project)" in the table, because it is very common to start sessions outside of projects. This is actually a requirement for new users who have no projects yet because there are no means on the homepage right now for users to create their own projects.

Project rows are displayed when there are no sessions that group up for a single project, and pick from a reduced set of data that derives only from the project. It also hides the check box control for that row and provides a convenient "New session" control to direct users to start a new session under that project.

The "new session" control is deliberately hidden for projects that already have single sessions to discourage users from adding multiple sessions to them. It is not a good practice to have more than one session running for the same project because it can easily lead to file contention from overlapping writes. It is still possible to start multiple sessions under the same project by checking exactly one check box and clicking on the "new session" button in the toolbar.

### Sorting (Grouped)

Sorting is performed both within and without each group of session rows to produce some kind of predictable result. The sorting functions are located in `src/lib/utils.ts`.

We first sort sub rows (sessions) in order to determine which row is considered "first" for that group, because that row represents the group when all of the groups are sorted next. All dates have their orders reversed by default. `undefined` values are counted as "less than" defined values, so they appear before defined values when sorting by ascending. We chose to place `undefined` before defined values because usually that implies a session or project is so new that it does not yet have that datum to populate.

### User-customizable column visibility

With the exception of the check boxes, project name, session name columns, every other data column can be hidden by the user. We offer a reasonable set of default-visible columns, but if a user truly wants to, they can turn everything off or on depending on how much horizontal space they have. Both the projects table and the jobs table offer column visibility customization, but only the project table stores the user's preference to local storage.

## Jobs

Launcher jobs power everything, including sessions, but we have to make a clear delineation between session jobs and workbench jobs as they are presented to users. The "workbench job" terminology refers to jobs that run headlessly, independently of sessions, and execute some unit of work. Only workbench jobs are displayed in the jobs table.

Session jobs are picked from the list of jobs received in the model based on their tags, which contain information about which sessions they belong to. Any other non-session jobs are sorted and displayed in the jobs table.

### Audited Jobs

Audited jobs are primarily meant to store job information indefinitely, whereas regular jobs are temporary and cleaned up after a predetermined period. It is important to note that the audited jobs API does not return information about an audited job until it completes execution. Before that it is just a regular job that contains a tag that identifies which audited job it will become. This means that the model can contain duplicate job entries between regular and audited jobs, and that we have to filter regular jobs out once we obtain its audited job equivalent.

Audited jobs are sourced from an entirely separate list and information about them comes from a different set of API calls:

- `get_completed_audited_jobs`: list all audited jobs
- `get_audited_job`: get single audited job
- `audited_job_status_stream`: status stream for single audited job (we just use the global status stream)
- `audited_job_output_stream`: log and err output for the audited job
- `get_auditing_details`: get the extra audited job details
- `download_audited_job_details`: package the auditing details into a zip and stream to the user for download

Audited jobs store information about their environment (os, arch, etc.), their execution context (R / Py version, etc.), and contain a digital signature (signature, algorithm, verification status, public key id). This is displayed to the user in the job details page along with the other standard job information.

### Fusing Jobs and Audited Jobs

Unlike ordinary launcher jobs, audited jobs are persisted in the workbench database indefinitely. At the time of writing, there is no API for sorting audited jobs globally so they are always returned by recency, and there is no "total count" stat so we cannot predetermine how many there are left to load. The onus remains on the homepage to fuse the regular and audited job lists together and provide sorting controls for what is currently visible.

The jobs page will attempt to load as many audited jobs as the API will allow (100), but if there are more jobs available, then we present a "load more" button to the user. We can tell if there are more jobs available when we load in all 100, anything less than that would indicate that there are no more to load. This is a hold-over until we can implement more comprehensive support for obtaining jobs from the database with a total count, already sorted according to whichever column the user specified. This will allow for us to make full use of TanStack Query's pagination support, and add proper pagination controls to the table.
temporary and
Other goodies would be filtering and searching through jobs, but we don't support that yet either.

## Launcher

The system of launcher files that live in the `src/launcher/` directory are essentially their own independent app. This code is ported from the legacy homepage which is why it looks so different from the way everything else is written. There is a more comprehensive spec for (ideal) launcher behavior here: https://positpbc.atlassian.net/wiki/spaces/IDEWB/pages/1645543592/Launcher+Behavior

The relevant interaction between the rest of the homepage and launcher has to do with how parameters are passed in.

- If nothing is selected then launcher assumes default behavior and any new sessions will not be launched into a project
- If a project is passed in then launcher picks the editor from it as the default
- If a session is passed in then launcher locks the editor and the name fields, and restores the launch configuration from that session. Only RStudio sessions support resuming.

Projects constrain which editors are allowed. If the project was originally an RStudio project, then all editor types (that have extension support) are permitted because it is just a folder. If the project was not originally RStudio-based, then all types _except_ RStudio can start a new session for it. As a reminder, at the time of writing there is no JupyterLab support for projects so we do not offer JupyterLab as an option when launching project sessions.

## Managed Credentials

The system of managed credentials is essentially an add-on to launcher and was also ported from the legacy codebase with minimal changes. We have moved the "management" portion of the managed credentials system into the new settings page. The launcher dialog now has a link to this page instead of opening another dialog over the launcher dialog.

In order to test any of the managed credentials integrations then you need access to them in Okta, and you need to be testing specifically on `localhost:8787`. For Databricks we've been testing with Databricks AWS as opposed to Databricks Azure. Snowflake doesn't have an Azure vs AWS distinction.

AWS roles are possible to fake by adding them manually using the CLI and then modifying the database.

```sh
sudo rstudio-server set-aws-role-arns {user} arn:aws:iam::012345678900:role/data-scientist,arn:aws:iam::012345678900:role/biostats-group
sudo sqlite3 /var/lib/rstudio-server/rstudio.sqlite
```

The `id_token`, `refresh_token`, and `token_expiry` entries in the `licensed_users` table require values in order for them to be considered "valid" and returned in the API response:

```sh
UPDATE licensed_users SET id_token="abcdef", refresh_token="123456", token_expiry="2125-07-05T02:51:52.669Z" WHERE user_name="{user}";
```

Databricks and Snowflake require additional configuration in `databricks.conf` and `snowflake.conf`.

Databricks and Snowflake config settings can be found here: https://positpbc.atlassian.net/wiki/spaces/IDEWB/pages/524746851/Managed+Credentials+Test+Apps

Config files are `databricks.conf` and `snowflake.conf` and follow this template:

```ini
[short-name]
account={Workspace/Account, if applicable (Snowflake)}
client-id={OAuth Client ID}
client-secret={Client Secret}

```

In order to start the auth flow, Databricks and Snowflake open a new tab with a URL determined by the back end. If the config is correct, then Workbench can use those credentials to obtain and store the oauth URL for that provider. These appear in the `oauth2_clients` table. The user completes the sign in process externally, which redirects back to a Workbench-hosted completion page that automatically closes itself. As mentioned above, this specific URL is set on the provider's side. The outgoing and ingoing domains must match, port included.

Throughout the duration of the flow, the homepage polls the oauth state in Workbench until it receives either a success or failure.

### Snowflake

Snowflake is more involved than Databricks in its auth requirements and available operations. It is important to understand that Snowflake authenticates at the role level rather than by account, and this informs the design of the UX.

- Signing in to Snowflake begins by completing the oauth workflow on the account, which grants access to the default role assigned to your user for that account.
- If the `allow-refresh-snowflake-roles` option is configured in `rserver.conf`, then all roles will immediately be loaded for you (enabled by default)
- Also, if the `allow-refresh-snowflake-roles` is configured, then a manual refresh control is available

The "Add role" functionality allows users to manually specify a role to auth. In some cases, such as the disabled auto-refresh case, the user will know they have access to a particular role but the role is not presented to them in the UI. "Add role" sends the user-specified role to Snowflake for authentication. If successful, then that new role is stored in the database as valid external app role for reuse when the user returns to the homepage. There is no pre-validation for adding roles; it either succeeds or fails on the Snowflake side.

### Resetting state

For testing purposes, sometimes it is useful to reset the external app roles in Workbench.

Databricks and Snowflake tokens are stored in the `oauth2_tokens` table. Additional snowflake role data are stored in the `external_app_roles` table.

## Themes

This is mostly just an aside. The current theme is determined by the class set on the `body` of the DOM, and managed by settings provider: `src/lib/settings/settings_provider.tsx`

Each theme maintains a minimum of AA (4.5:1) contrast for critical elements. High contrast has minimum of AAA (7:1), and disables some opacity effects to improve contrast.
