# pwb-jupyterlab

<!--- 

===============
Developer Note: 
===============

This is the developer-only README for developing the extension. Any information that could be useful for an end-user should go in the public-facing extensions/README.md that's displayed on the extension's PyPI page.


Q: What's the difference between pwb-jupyterlab and workbench-jupyterlab?

Short Answer: pwb-jupyterlab is for JupyterLab 4 and Workbench. workbench-jupyterlab is for Jupyterlab 3 and Workbench

Longer Answer: Normally the process for releasing a JupyterLab 4-compatible extension is to increment the major extension version. 
Unfortnunately, for our case, versions of Posit Workbench older than 2023.09 have a bug where a jupyter session will always download the most recent version of the jupyterlab extension. 

This means if we release a 2.x version of workbench-jupyterlab specifically for Jupyterlab 4, then suddenly every customer with an older than 2023.09 and Jupyterlab 3 will have broken jupyterlab environments.
Releasing patches for 3 (at the time of writing) previous versions of Workbench would be very expensive, so we opted to creating pwb-jupyterlab going forward. 

workbench-jupyterlab can be deprecated in December 2024 once all the released versions with the bug have fallen out of support. The expectation is that we will NOT need to create new extensions for new versions of JupyterLab going forward, and can fall back to the normal method of incrementing the MAJOR version number of this extension for JupyterLab 5+.
--->

This directory contains the JupyterLab plugins for integrating JupyterLab (versions >=4.x) with various PWB functions. View `./extension/README.md` for public-facing information about the plugin's features and requirements.

Developing for JupyterLab 3.x? You'll want to use the legacy `workbench_jupyterlab` extension instead.

## Development

This extension is composed of:
- a Python package named `pwb_jupyterlab` for the server extension, and 
- a NPM package named `pwb_jupyterlab` for the frontend extension.

### Requirements

- Python >= 3.12.1
  - Python build/test packages:
    - `pip install twine build jupyter jupyterlab pytest pytest-jupyter numpy matplotlib`
- NodeJS

### Building the Extension

To install the extension for development run the following commands in `./extensions/`.  You can install the extension for only the user you planning on testing with, or you can install it for all users by using `sudo`. If installing under `sudo` make sure your `sudo` user is using the same `python`/`pip`/`jupyter`/etc. dependencies that you will be developing/building with.

```
# install dependencies and the server component
pip install [--break-system-packages] -ve .

# create a symlink to track development changes to the extension
jupyter labextension develop --overwrite .

# Rebuild the frontend Typescript
jlpm run build
```
This installs the extension's dependencies and creates a symlink from the JupyterLab source directory (likely `/usr/share/jupyter/labextensions`). 

### Iterating on Builds

After running the above commands, you can iterate on the extension in several ways

#### Iterating Manually

To rebuild the frontend re-run `jlpm run build`. 
To rebuild the server extension re-run `pip install [--break-system-packages] -ve .`. 

#### Iterating with `watch`

You can watch the source directory and run JupyterLab at the same time in different terminals to watch for changes in the extension's source and automatically rebuild the extension.

```bash
# Watch the source directory in one terminal, automatically rebuilding when needed
jlpm watch
# Run JupyterLab in another terminal
jupyter lab
```

With the `watch` command running, every saved change will immediately be built locally and available in your running JupyterLab. Refresh JupyterLab to load the change in your browser (you may need to wait several seconds for the extension to be rebuilt).

By default, the `jlpm run build` command generates the source maps for this extension to make it easier to debug using the browser dev tools. To also generate source maps for the JupyterLab core extensions, you can run the following command:

```bash
jupyter lab build --minimize=False
```

#### Iterating with VS Code

You can iterate on the server extension without PWB integration, through VS Code, by following the instructions under [[### Debugging]].

### Debugging

The frontend portion of this extension can be debugged using the browser's developer tools.

To debug the server extension, you can use VS Code and VS Code's Python extension:
* Create a symlink from `./tools/__main.py` to `./extensions/pwb_jupyterlab/.`
* Open `__main.py` in VS Code and run the file with the debugger

### Testing the extension

#### Server tests

This extension is using [Pytest](https://docs.pytest.org/) for Python code testing.

Install test dependencies (needed only once):

```sh
pip install -e ".[test]"
# Each time you install the Python package, you need to restore the front-end extension link
jupyter labextension develop . --overwrite
```

To execute them, run:

```sh
pytest -vv -r ap --cov pwb_jupyterlab
```

#### Frontend tests

This extension is using [Jest](https://jestjs.io/) for JavaScript code testing.

To execute them, execute:

```sh
jlpm
jlpm test
```

### Packaging

To package the build, you'll need to install the `build` Python package:

```
pip install build
```

If you want to use a custom version number to make it clear that you have your own development build installed locally, run
```
EXT_VERSION=123.4.5 node ./configure.mjs
```
to set the version in the `package.json` file. This script modifies the file, so remember to revert this change when checking in code.

From the extension's source directory, create `dist/pwb_jupyterlab-*.whl` and install it by running:

```
python -m build
sudo pip install dist/pwb_jupyterlab-0.1.0-py3-none-any.whl
```
> `sudo` is used with pip to install the extension system wide
> it can be omitted to install on a per-user basis

Official release and packaging will be handled by the Jenkins job `pwb-jupyterlab`. To test your changes against a similar environment before committing, navigate to this directory and run the following commands:

```
git clean -ffdx
docker build . -t build-jup-ext
docker run -u jenkins:jenkins -it --platform linux/amd64 --mount type=bind,source="$(pwd)",target=/app build-jup-ext bash
cd app
sudo chown -R jenkins:jenkins *
cd extensions
EXT_VERSION=x.99.999 node ./configure.mjs #optional if testing with custom version
jlpm install
jlpm build
python -m build
pip install ./dist/pwb_jupyterlab-x.99.99-py3-none-any.whl
pytest --jenkins
cd ui-tests
jlpm install
jlpm playwright test * playwright will hang when run outside of CI, it's ok to manually end this process locally
```

When the build is successful, this creates a `dist/` directory with `pwb_jupyterlab-x.99.999.tar.gz` and `pwb_jupyterlab-x.99.999-py3-none-any.whl`, and runs the `pytest` and `playwright` tests. All tests will pass or be skipped. The `x` in `x.99.999` is whatever the current `{MAJOR}` version number is for the extension.

## Releasing

The `jupyter labextension` command requires semantic versioning following the `{MAJOR}.{MINOR}.{PATCH}` pattern. All major version releases should be published to PyPI which requires manually setting the `PYPI_UPLOAD` parameter in the Jenkins job.

To ensure a clean major release number, test builds should be created with the prior release's major and minor values, only incrementing the patch number, until a manual build is run to increment the major release number. At this point, the default version parameter values in `./Jenkinsfile` should be updated to build with the major release number.
