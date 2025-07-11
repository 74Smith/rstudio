# Working with these docs <!-- omit in toc -->

- [Preview the docs locally](#preview-the-docs-locally)
  - [Preview `variables` locally](#preview-variables-locally)
- [Previewing docs in a live environment](#previewing-docs-in-a-live-environment)
- [Testing](#testing)
  - [Testing the CI build process locally](#testing-the-ci-build-process-locally)
  - [Testing against the build server](#testing-against-the-build-server)
  - [Testing internal docs links](#testing-internal-docs-links)
- [Backporting changes to previously released versions](#backporting-changes-to-previously-released-versions)

## <a id="preview-local"></a>Preview the docs locally

1. [Install Quarto](https://quarto.org/docs/getting-started/installation.html).
    * Download the CLI [here](https://github.com/quarto-dev/quarto-cli/releases/latest)
    * Install the Quarto R Package with `install.packages("quarto")`
2. Clone [rstudio-pro](https://github.com/rstudio/rstudio-pro)
3. Open up `rstudio-pro/docs/server` in your favorite IDE (or `rstudio-pro/docs/desktop` to work on the desktop admin guide).
    * There is an Rproj file in `rstudio-pro/docs/server` and in `rstudio-pro/docs/desktop`. Also, the daily build of RStudio has nice support for developing in Quarto.
4. Serve the project.
    * From RStudio, enter `quarto::quarto_preview()`
    * From the command line, `quarto preview` from within the `rstudio-pro/docs/server`, `rstudio-pro/docs/desktop`, `rstudio-pro/docs/user/rstudio` or `rstudio-pro/docs/user/workbench` directory

This will serve the site to your web browser. Quarto will detect when you make changes to any of the `qmd` files and rerender that page.
An exception to this is if the page contains code - Quarto will not rerender this during `quarto serve`.
You need to render it manually with `quarto render file_name.qmd` (on the command line) or `quarto_render("file_name.qmd")` (in R).
Note that you **do not** need to stop the server while doing this.

After making your changes, it is recommended that you [test the build locally](#test-local) and visually inspect the results (either in the `_site` directory or the resulting `rstudio-server-pro*zip` folder) to make sure that your changes will show up in the final site. Additionally, if you've made changes that could impact the build process, it is also recommended you [test against the build server](#test-build-server).

### <a id="preview-variables"></a>Preview `variables` locally

To preview/test variables locally:

1. Copy `_variables.yml.ini` to `_variables.yml`.
2. In the `_variables.yml` file, replace the variable definitions with the value(s) that you want to preview. For example, replace:

   ```shell
   version: ${CPACK_PACKAGE_VERSION}
   buildType: ${RSTUDIO_BUILD_TYPE}
   revision: ${CPACK_DOCS_REVISION}
   ```

    with

    ```shell
    version: 2024.04.0
    buildType: dev
    revision: 9999
    ```

3. Serve the project locally and review variables throughout the guide.

## <a id="preview-draft"></a>Previewing docs in a live environment

Name your git branch like `docs-draft-<name>` to have CI upload a draft to the docs website. When the build is complete, you can find the docs at `https://docs.posit.co/ide/server-pro/draft/<name>` for Workbench.

## <a id="testing"></a>Testing

### <a id="test-local"></a>Testing the CI build process locally

To test that the Jenkinsfile build works properly, do the following.

#### <a id="generate"></a>Generate \_quarto.yml and \_variables.yml <!-- omit in toc -->

```shell
cd docs
docker build --tag rstudio/docs .
cd server
docker run -it --mount type=bind,source="$(pwd)",target=/app rstudio/docs bash

cd /app
RSTUDIO_BUILD_TYPE=Dev RSTUDIO_VERSION_MAJOR=2023 RSTUDIO_VERSION_MINOR=09 RSTUDIO_VERSION_PATCH=0 RSTUDIO_VERSION_SUFFIX=-dev+999.pro1 cmake .
```

Note that the `cmake` command needs to be run in the `docs/server` folder.

This command populates the version number that appears in the final docs.
Feel free to change the various `RSTUDIO_*` variables.
The final version number will be made from these variables and will show up in `_variables.yml` and `_quarto.yml`.

#### <a id="local-run"></a>Run the build <!-- omit in toc -->

Afterwards, exit the container, reenter the container from the project root directory, and `cd` back to the Quarto docs directory before running `make` to mimic the build pipeline on Jenkins:

```shell
## Exit container & cd to root directory in order to test build in proper directory
cd ../..
docker run -it --mount type=bind,source="$(pwd)",target=/app rstudio/docs bash
cd app/docs/server
make build
```

### <a id="test-build-server"></a>Testing against the build server

You can run `pro-docs-pipeline` against your branch by going to the [Jenkins Dashboard](https://build.rstudioservices.com/job/IDE/job/pro-docs-pipeline/build?delay=0sec) and putting the name of your branch in the `branch_name` field (and the `git_revision` build to be safe)

### <a id="check-links"></a>Testing internal docs links

Links and references to pages and sections in the docs can be easy to break if you change the title of a section and it doesn't have an ID assigned to it. This creates a broken link that can be difficult to notice until the docs are already published. To test your changes and look for any newly broken links you can run either `make test`, or just `make` to build and check for broken links.

Broken links are also checked on doc builds. If your PR broke a link, it's your responsibility to fix it.

## <a id="Backporting-changes"></a>Backporting changes to previously released versions

To learn more about revising already released documentation, see the [Releasing Documentation](https://github.com/rstudio/rstudio-pro/wiki/Releasing-Documentation#release-notes) wiki.
