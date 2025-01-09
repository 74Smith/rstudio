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

I haven't tested this formally yet, but that's the idea. Change `vite.config.js` as needed to accomplish in practice.

## Building

```bash
npm run build
```

Will build both the go binary and the web app for production. I have not configured a proper build script for go yet, but eventually this needs to replace the gopath and add the ldflags to strip debug symbols.

## Packaging

We 100% need to be able to package all of our files into `.deb` or `.rpm` format for easy installations, but I haven't looked into doing this yet.
