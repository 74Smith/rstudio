module github.com/rstudio/rstudio-pro/src/go/admin_ui

go 1.24.0

require github.com/rstudio/rstudio-pro/src/go/slogger v0.0.0

require (
	github.com/julienschmidt/httprouter v1.3.1-0.20200921135023-fe77dd05ab5a
)

replace github.com/rstudio/rstudio-pro/src/go/slogger => ../slogger

replace github.com/rstudio/rstudio-pro/src/go/common => ../common
