
# RStudio Tutorial API

## Overview

This document describes the RStudio Tutorial API, which provides an interface for driving automated interactions with the RStudio IDE from a self-paced education environment. The Tutorial API assumes that RStudio is hosted within an `<iframe>` with the tutorial content surrounding it (e.g. in a sidebar).

This document describes the basic workings of the Tutorial API. Note that the examples provided will assume the following regarding the domains utilized:

- The main host page is served from domain *http://localhost:8080*
- The RStudio IDE is served from domain *http://localhost:8787*

## Configuration

The RStudio Tutorial API is not enabled by default. To enable it you should add the following entries to the config file at
**/etc/rstudio/rsession.conf**:

```ini
tutorial-api-enabled=1
tutorial-api-client-origin=http://localhost:8080
```

Where the value of the `tutorial-api-client-origin` option specifies the domain and port where your host page is served from (this is used by RStuido to validate that API calls are coming from an approved domain).

## Interface

You can access the Tutorial API by including [rstudio.js](rstudio.js) within your host page. This will enable you to instantiate an `RStudio` object that has a connection to the RStudio IDE within an iframe. For example, if the IDE were hosted in an iframe as follows:

```html
<iframe id="rstudio" src="http://localhost:8787"></iframe>
```

Then you would instantiate an RStudio object as follows:

```js
var RStudio = new RStudio(document.getElementById("rstudio"), 
                          "http://localhost:8787");
```

Note that you should be sure to do this only after the host page has loaded (so that you can obtain a valid reference to the iframe hosting the RStudio IDE).






