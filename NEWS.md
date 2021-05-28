
## RStudio 1.5 "Ghost Orchid" Release Notes

### Logging

* In an effort to help make the RStudio Team products more cohesive, logging has been changed significantly.
* By default, server logs will now be written to file instead of syslog. Warnings and errors will still log to syslog. This can be controlled by the `warn-syslog` parameter in `logging.conf`.
* By default, server logs will now be written under `/var/log/rstudio/rstudio-server`.
* Logs can now be written in JSON lines format.
* Reloading the logging.conf configuration by sending a SIGHUP to the `rserver` process will now cause all RStudio managed subprocesses to also refresh their logging configuration.
* Logging can now be partially configured using environment variables (`RS_LOGGER_TYPE`, `RS_LOG_LEVEL`, `RS_LOG_MESSAGE_FORMAT`, and `RS_LOG_DIR`).
* Log files will now rotate by time in addition to the existing rotation by file size. This can be controlled by the `rotate-days` parameter in `logging.conf`.
* For more information, see section 2 of the Admin Guide.

### Bugfixes

* Fixed issue where .md, .py, .sql, and .stan files had duplicate event handlers (#9106)
* Fixed issue where output when running tests could be emitted in wrong order in Build pane (#5126)
* Fixed issue where RStudio could crash when viewing a malformed data.frame (#9364)
* Fixed issue where completion tooltip was erroneously shown in multi-line strings in some cases (#8677)
* Fixed issue with autocompletion of column names within native-piped R expressions (#9385)

### Misc

* Add option to synchronize the Files pane with the current working directory in R (#4615)
* Add new *Set Working Directory* command to context menu for source files (#6781)
* Local background jobs can now be replayed (#5548)
* Improved display of R stack traces in R functions invoked internally by RStudio (#9307)
* The "auto-detect indentation" preference is now off by default. (#9211) 
* **BREAKING:** RStudio Desktop Pro only supports activation with license files (Pro #2300)
* Added AWS Cognito support to openid integration (Pro #2313)

