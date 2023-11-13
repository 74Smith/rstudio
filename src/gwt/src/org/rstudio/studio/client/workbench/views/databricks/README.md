# databricks ui pane

- [posit-databricks-ui](https://github.com/rstudio/posit-databricks-ui) repo

## how to run the databricks ui with RStudio IDE

In your local clone of [posit-databricks-ui](https://github.com/rstudio/posit-databricks-ui), follow the README instructions there to set your Vite environment variables and run the UI.

For example, this is Sharon's setup on her Mac:

```bash
export VITE_OUTDIR=/Users/sharon/rstudio-pro/src/gwt/www/js/databricks
export VITE_BASE=/js/databricks

echo $VITE_OUTDIR
echo $VITE_BASE

pnpm watch
```

In this repo, build and run the IDE as usual. Upon opening the IDE, you should see the Databricks pane in the top-right quadrant. If you don't see the Databricks pane, you may need to go to Tools > Global Options > Pane Layout and ensure the Databricks checkbox is selected in your pane layout.

## Environment Variables
These environment variables configure the Databricks host and personal authentication token when making requests to the Databricks API.

`DATABRICKS_HOST` - e.g. https://rstudio-partner-posit-default.cloud.databricks.com

`DATABRICKS_TOKEN` - Your personal access token generated from your Databricks account under Developer.

## Experimental Builds
Commit `Set up test build for Linux` modifies the Linux build to not publish the build artifact to the dailies site.

To generate an experimental build, go to:
https://build.posit.it/job/IDE/job/Pro-Builds/job/Platforms/job/linux-pipeline/job/databricks-build/

Click on the `Build with Parameters` action. Change these options from the defaults:

`RSTUDIO_VERSION_PATCH=0`

`DAILY=false`

`PUBLISH=true` - This *does not* publish the build to RStudio Dailies but will upload the package to Amazon S3

A link will be generated in the Publish build stage to the file in Amazon S3. It should be something like this: https://rstudio-ide-build.s3.amazonaws.com/server/jammy/amd64/rstudio-workbench-2023.09.0-hourly-310.pro14-amd64-experimental.deb.

## relevant code

- [DatabricksPane.java](./DatabricksPane.java) is the main driver of the pane
- [databricks/message](./message) directory is where the data / json structures are defined (separated into Request and Response classes)

## stubbed code

At the moment, other code not mentioned above may not be actively utilized, but may fulfill some code design patterns to match other panes in the IDE.

---

## available RPC request/response types

See the `onMessage()` method in [DatabricksPane.java](./DatabricksPane.java).
