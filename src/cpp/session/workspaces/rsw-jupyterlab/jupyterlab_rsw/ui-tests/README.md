# Tests

These automated tests use Playwright. They produce a video to help debugging.

## Test on docker

1. From `rstudio-pro/src/cpp/session/workspaces/rsw-jupyterlab/jupyterlab_rsw`, compile the extension:

```
jlpm install
jlpm run build:prod
```

2. Execute the docker stack:

```
docker-compose -f ./end-to-end-tests/docker-compose.yml build --no-cache
docker-compose -f ./end-to-end-tests/docker-compose.yml run --rm e2e
docker-compose -f ./end-to-end-tests/docker-compose.yml down
```

## Test locally

1. From `rstudio-pro/src/cpp/session/workspaces/rsw-jupyterlab/jupyterlab_rsw`, compile the extension:

```
jlpm install
jlpm run build:prod
```

2. Start JupyterLab with the extension installed:

```
jupyter lab --ServerApp.token= --ServerApp.password=
```

3. From `rstudio-pro/src/cpp/session/workspaces/rsw-jupyterlab/jupyterlab_rsw`, execute the Playwright tests:

```
cd ui-tests
jlpm install
npx playwright install
npx playwright test
````
