module github.com/rstudio/rstudio-pro/src/go/admin_ui

go 1.24.0

require github.com/rstudio/rstudio-pro/src/go/slogger v0.0.0

require github.com/julienschmidt/httprouter v1.3.1-0.20200921135023-fe77dd05ab5a

require (
	github.com/kr/pretty v0.2.1 // indirect
	github.com/kr/text v0.1.0 // indirect
	golang.org/x/sys v0.31.0 // indirect
	gopkg.in/check.v1 v1.0.0-20201130134442-10cb98267c6c // indirect
	gopkg.in/ini.v1 v1.67.0 // indirect
)

replace github.com/rstudio/rstudio-pro/src/go/slogger => ../slogger

replace github.com/rstudio/rstudio-pro/src/go/common => ../common
