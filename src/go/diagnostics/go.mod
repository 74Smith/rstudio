module github.com/rstudio/rstudio-pro/src/go/diagnostics

go 1.21.0

toolchain go1.24.5

require github.com/urfave/cli/v3 v3.0.0-alpha9

require github.com/xrash/smetrics v0.0.0-20201216005158-039620a65673 // indirect

// local shared packages
replace github.com/rstudio/rstudio-pro/src/go/slogger => ../slogger
