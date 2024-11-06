package main

import (
	"github.com/rstudio/rstudio-pro/src/go/common"
)

type MigrateOptions struct {
  common.DBOptions
  LogFile           string
}

func NewMigrateOptions() *MigrateOptions {
  return &MigrateOptions{
    DBOptions: *common.NewDBOptions(),
    LogFile:   "./migrate.log",
  }
}
