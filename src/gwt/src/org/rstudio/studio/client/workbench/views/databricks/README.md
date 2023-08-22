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

## relevant code

- [DatabricksPane.java](./DatabricksPane.java) is the main driver of the pane
- [databricks/message](./message) directory is where the data / json structures are defined (separated into Request and Response classes)

## stubbed code

At the moment, other code not mentioned above may not be actively utilized, but may fulfill some code design patterns to match other panes in the IDE.

---

## available RPC request/response types

See the `onMessage()` method in [DatabricksPane.java](./DatabricksPane.java).
