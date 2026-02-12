module github.com/rstudio/rstudio-pro/src/go/upgrade-cli

go 1.24.5

require (
	github.com/rstudio/rstudio-pro/src/go/slogger v0.0.0
	github.com/urfave/cli/v3 v3.4.1
)

replace github.com/rstudio/rstudio-pro/src/go/slogger => ../slogger
