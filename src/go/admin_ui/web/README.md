# Admin UI Frontend

Web application that powers the admin UI. Typescript, React, Tailwind, Vite, with ShadCN components.

## Installation

```sh
npm install
```

## Usage

For development, do not `npm run dev` in this directory. Instead, change to the parent directory first and `npm run dev` there. See the parent README for more information.

The app assumes a back end server is running on `http://0.0.0.0:3031` during development.

## Mock Backend Server

There is a mock backend server at `src/lib/mocks/server.ts`. It will respond to the basic APIs, but not maintain any state. You can start it by running:

```
npm run mockbackend
```

It will listen on `http://0.0.0.0:3031`, just like the assumed real backend.

## Linting

We use eslint and prettier.

## Testing

Testing with vitest. Tests are colocated in separate files in the same folder as their implementation. Simply include the tests in a file with the suffix `.test.ts`.

```sh
npm run test
```

## Routing

Routing is performed using [React Router](https://reactrouter.com/home) as a library.
