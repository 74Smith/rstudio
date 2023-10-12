
## RStudio 2023.09.1 "Desert Sunflower" Release Notes

### Deprecated / Removed
#### Posit Workbench
- We have removed support for decrypting or providing encrypted database passwords for the internal PostgreSQL database. Instead, we now strongly recommend a more robust authentication mechanism, such as SSL certificate-based authentication. When a password appears to be encrypted, Workbench will log a warning, and attempt to use it as an unencrypted password. For more information please see the [Posit Workbench admin guide section on PostgreSQL](https://docs.posit.co/ide/server-pro/2023.09.1/database/configuration.html#postgresql). 

### New
#### RStudio IDE
- 

#### Posit Workbench
- 

### Fixed
#### RStudio IDE
- Fixed issue preventing enabling screen reader mode (#13710)

#### Posit Workbench
- Fixed issue that caused start up crash in environments with encrypted database passwords. (rstudio-pro#5228)

