## Posit Workbench 2026.04.0 "Globemaster Allium" Release Notes

### New
- (rstudio-pro#9933): Moved the Positron Pro custom bootstrap extensions directory from `/usr/lib/rstudio-server/bin/positron-server/extensions/custom-bootstrap` to `/etc/rstudio/positron-custom-bootstrap`. Existing extensions are migrated automatically on upgrade.

### Fixed
- (rstudio-pro#10071) Fixed an issue where `get_audited_job_details` returned HTTP 500 when public key files were missing
- (rstudio-pro#3334) Fixed an issue where durations over 24 hours would render incorrectly in the admin dashboard

### Upgrade Instructions

### Dependencies
- Node.js 22.20.0 (vscode server)
- Launcher 2.21.0
- rserver-saml 0.9.2
