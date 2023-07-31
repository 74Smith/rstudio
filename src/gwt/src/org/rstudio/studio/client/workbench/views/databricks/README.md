# databricks ui pane

- [posit-databricks-ui](https://github.com/rstudio/posit-databricks-ui) repo

## how to run the databricks ui with RStudio IDE

Currently this is hacky and a bit awkward. This will improve once we sort out how we want to include the databricks UI in the IDE (git submodule?).

1. Start the [posit-databricks-ui](https://github.com/rstudio/posit-databricks-ui) app (expose the dev server as noted under `Development`; I do `pnpm dev`)
2. Start the IDE locally (I do `gwt devmode` for GWT and `npm start` the electron app)
3. Open up the browser dev console and you should see a `postMessage` error message
4. See NOTE in `posit-databricks-ui/src/client/host_messaging.ts` on how to resolve this ([link](https://github.com/rstudio/posit-databricks-ui/blob/8208e6017d5e68e1be4c057bfe5566f81e2f4808/src/client/host_messaging.ts#L8-L14))
5. Save your changes in `posit-databricks-ui/src/client/host_messaging.ts` to hot reload the fix
    - note that if you stop running the IDE and restart it, you'll need to update the port in this file again
    - you can `Reload UI` in the IDE instead of restarting the IDE to avoid this

I've added `console.log` statements so we can see the events we're sending/receiving in the browser console.

## relevant code

- [DatabricksPane.java](https://github.com/rstudio/rstudio-pro/blob/feature/databricks-pane/src/gwt/src/org/rstudio/studio/client/workbench/views/databricks/DatabricksPane.java) is the main driver of the pane
- [databricks/message](https://github.com/rstudio/rstudio-pro/tree/feature/databricks-pane/src/gwt/src/org/rstudio/studio/client/workbench/views/databricks/message) is where the data / json is defined
    - [DatabricksThemeData.java](https://github.com/rstudio/rstudio-pro/blob/feature/databricks-pane/src/gwt/src/org/rstudio/studio/client/workbench/views/databricks/message/DatabricksThemeData.java) has the hardcoded theme data at the moment
