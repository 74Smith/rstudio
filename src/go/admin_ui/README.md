## Setup

```bash
npm install

cd web && npm install
```

## Development

```bash
npm run dev
```

This rebuilds the go binary, then starts the go binary and also starts the Vite dev server in the `web` directory

All development work should be done on port `3030` while the go server runs on `3031`. Any API requests should be written through the `/api/v1` route because Vite is configured to proxy those requests through to the go server on `3031`. This means you don't have to deal with CORS while developing, and switching to a built version should not introduce any further issues.

## Building

```bash
npm run build
```

Will build both the go binary and the web app for production. 
