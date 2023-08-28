module github.com/rstudio/rstudio-pro/src/go/user_service

go 1.18

require (
	github.com/imulab/go-scim/pkg/v2 v2.2.0
	github.com/jackc/pgx/v5 v5.4.2
	github.com/julienschmidt/httprouter v1.3.1-0.20200921135023-fe77dd05ab5a
	github.com/mattn/go-sqlite3 v1.14.12
	github.com/satori/go.uuid v1.2.0
	github.com/spf13/cobra v1.4.0
	github.com/spf13/pflag v1.0.5
	gopkg.in/check.v1 v1.0.0-20201130134442-10cb98267c6c
	gopkg.in/ini.v1 v1.66.4
)

require (
	github.com/inconshreveable/mousetrap v1.0.0 // indirect
	github.com/jackc/pgpassfile v1.0.0 // indirect
	github.com/jackc/pgservicefile v0.0.0-20221227161230-091c0ba34f0a // indirect
	github.com/kr/pretty v0.3.0 // indirect
	github.com/kr/text v0.2.0 // indirect
	github.com/rogpeppe/go-internal v1.6.1 // indirect
	github.com/stretchr/objx v0.5.0 // indirect
	golang.org/x/crypto v0.11.0 // indirect
	golang.org/x/text v0.11.0 // indirect
)

replace github.com/imulab/go-scim/pkg/v2 => github.com/atheriel/go-scim/pkg/v2 v2.2.1-0.20220421205615-4844c3ea2a90
