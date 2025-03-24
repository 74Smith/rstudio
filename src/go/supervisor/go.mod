module github.com/rstudio/rstudio-pro/src/go/supervisor

go 1.22

toolchain go1.22.3

require (
	github.com/google/go-cmp v0.6.0
	github.com/rstudio/rstudio-pro/src/go/rpc v0.0.0
	github.com/rstudio/rstudio-pro/src/go/slogger v0.0.0
)

require (
	github.com/davecgh/go-spew v1.1.1 // indirect
	github.com/google/uuid v1.6.0 // indirect
	github.com/pmezard/go-difflib v1.0.0 // indirect
	github.com/stretchr/testify v1.10.0 // indirect
	github.com/zcalusic/sysinfo v1.1.2 // indirect
	gopkg.in/yaml.v3 v3.0.1 // indirect
)

replace (
	github.com/rstudio/rstudio-pro/src/go/rpc => ../rpc
	github.com/rstudio/rstudio-pro/src/go/slogger => ../slogger
)
