## Limiting Access to Features

Besides the limits on package installation and CRAN repository editing described in the previous section there are a number of other limits that can be specified. The following describes all of the options that can be used to limit features.

*/etc/rstudio/rsession.conf*

`allow-vcs`

:    Allow access to Git and SVN version control features.

`allow-vcs-executable-edit`

:    Allow editing of the underlying Git or SVN executable.

`allow-package-installation`

:    Allow installation of packages using the Packages Pane (note that even if this is set to 0 it's still possible to install packages using `utils::install.packages` from the command line).

`allow-r-cran-repos-edit`

:    Allow editing of the CRAN repository used for package downloads (note that it's still possible to specify an alternate repository using the `repos` parameter of `utils::install.packages`).

`allow-shell`

:    Allow access to the Tolls -> Shell dialog (note that it's still possible to execute shell commands using the `system` function).

`allow-file-downloads`

:    Allow downloading files using the Export command in the Files Pane.

`allow-rpubs-publish`

:    Allow HTML documents created with R Markdown or R Presentations to be published to the RPubs publishing services (http://rpubs.com).

All of these features are enabled by default. Specify `0` to disable access to the feature.

Note that these options should be specified in the `/etc/rstudio/rsession.conf` configuration file (rather than the main rserver.conf configuration file).
