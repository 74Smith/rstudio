module github.com/rstudio/rstudio-pro/src/go/user_service

go 1.23rc1

require (
	github.com/imulab/go-scim/pkg/v2 v2.2.0
	github.com/jackc/pgx/v5 v5.7.4
	github.com/julienschmidt/httprouter v1.3.1-0.20200921135023-fe77dd05ab5a
	github.com/mattn/go-sqlite3 v1.14.18
	github.com/rstudio/rstudio-pro/src/go/common v0.0.0-00010101000000-000000000000
	github.com/rstudio/rstudio-pro/src/go/slogger v0.0.0
	github.com/spf13/cobra v1.4.0
	github.com/stretchr/testify v1.8.1
	gopkg.in/check.v1 v1.0.0-20201130134442-10cb98267c6c
	kernel.org/pub/linux/libs/security/libcap/cap v1.2.73
)

require (
	github.com/davecgh/go-spew v1.1.1 // indirect
	github.com/gofrs/uuid/v5 v5.0.0 // indirect
	github.com/google/uuid v1.6.0 // indirect
	github.com/inconshreveable/mousetrap v1.0.0 // indirect
	github.com/jackc/pgpassfile v1.0.0 // indirect
	github.com/jackc/pgservicefile v0.0.0-20240606120523-5a60cdf6a761 // indirect
	github.com/jackc/puddle/v2 v2.2.2 // indirect
	github.com/kr/pretty v0.3.0 // indirect
	github.com/kr/text v0.2.0 // indirect
	github.com/pmezard/go-difflib v1.0.0 // indirect
	github.com/rogpeppe/go-internal v1.6.1 // indirect
	github.com/spf13/pflag v1.0.5 // indirect
	golang.org/x/crypto v0.31.0 // indirect
	golang.org/x/sync v0.10.0 // indirect
	golang.org/x/sys v0.29.0 // indirect
	golang.org/x/term v0.28.0 // indirect
	golang.org/x/text v0.21.0 // indirect
	gopkg.in/yaml.v3 v3.0.1 // indirect
	kernel.org/pub/linux/libs/security/libcap/psx v1.2.73 // indirect
)

replace github.com/imulab/go-scim/pkg/v2 => github.com/posit-dev/go-scim/pkg/v2 v2.2.1-0.20230928161400-0d164afa78da

replace github.com/rstudio/rstudio-pro/src/go/slogger => ../slogger

replace github.com/rstudio/rstudio-pro/src/go/common => ../common
