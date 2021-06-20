---
knit: quarto render
---
## RStudio Connect Server

Users of RStudio can publish content to [RStudio Connect](https://www.rstudio.com/products/connect/). To do so, they must first specify the RStudio Connect server they wish to use. You can set the default RStudio Connect server URL to use when users are connecting to an account. To do so, use the `default-rsconnect-server` option:

*/etc/rstudio/rsession.conf*

```ini
default-rsconnect-server=http://connectserver/
```

