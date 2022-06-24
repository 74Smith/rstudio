# Tests

These automated tests use Playwright. They produce a video to help debugging.

## Test on docker

1. From `rstudio-pro/src/cpp/session/workspaces/workbench-jupyterlab/workbench_jupyterlab`, compile the extension:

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

1. From `rstudio-pro/src/cpp/session/workspaces/workbench-jupyterlab/workbench_jupyterlab`, compile the extension:

```
jlpm install
jlpm run build:prod
```

2. Start JupyterLab with the extension installed:

```
RS_SESSION_URL='/s/d5de821f2ed7248996422/' RS_URI_SCHEME='http://' jupyter lab --ServerApp.token= --ServerApp.password= &>/dev/null &
```

3. From `rstudio-pro/src/cpp/session/workspaces/workbench-jupyterlab/workbench_jupyterlab/ui-tests`, execute the Playwright tests:

```
jlpm install
npx playwright install
npx playwright test
````
