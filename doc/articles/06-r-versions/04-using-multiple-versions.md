## Using Multiple Versions of R Concurrently

### Determining Available Versions

RStudio Server scans for and automatically discovers versions of R in the following locations:

```bash
/usr/lib/R
/usr/lib64/R
/usr/local/lib/R
/usr/local/lib64/R
/opt/local/lib/R
/opt/local/lib64/R
/opt/R/*
/opt/local/R/*
```

This is described in more detail in the [Recommended Installation Directories] section. If you have installed versions of R in alternate locations you can list them within the `/etc/rstudio/r-versions` configuration file (note that this file is not created by default so you'll need to create it if doesn't already exist). For example:

*/etc/rstudio/r-versions*

```ini
/opt/R-3.2.1
/opt/R-devel-3.3
```



In addition, any version of R referenced in an `r-version` directive within [User and Group Profiles] is also recognized.

#### Excluding Versions

If you have versions of R on your system that would normally be picked up by automatic scanning but which you'd like to exclude, the most straightforward thing to do is to disable R version scanning altogether and explicitly specify all versions you'd like to use in `/etc/rstudio/r-versions`. For example:

*/etc/rstudio/rserver.conf*

```ini
r-versions-scan=0
```

### Switching Between Versions

To switch between versions of R you use the version menu near the top right of the IDE:

![Switching Versions](images/SwitchVersions.png)

After switching, the specified version will be used for the duration of the current session (see the section on [Multiple R Sessions] for more details on the lifetime of sessions). Newly created R sessions will continue to use whatever default R version has been configured for the user.

#### Preserving Versions for Projects

It's often useful to preserve the version used within an R project irrespective of whatever the current default R version is for a user. This is in fact the behavior by default for RStudio projects however can be changed from the the **General** pane of the **Global Options** dialog.

This configuration enables users to easily migrate projects one-by-one to a new version of R after it's been confirmed that all the code continues to work as expected under the new version.

### Disabling Use of Multiple Versions

If you want to prevent users from being able to change R versions entirely you can use the `r-versions-multiple` option:

**/etc/rstudio/rserver.conf**

```ini
r-versions-multiple=0
```

You can also configure this on a per-user or per-group basis by specifying the `r-versions-multiple` option within [User and Group Profiles].





