## User Limits with ulimit

### Enabling Limits

By adding the following line to the R session PAM profile you enable the enforcement of per-user or per-group resource limits based on the contents of the file `/etc/security/limits.conf`:

```ini
session    required   pam_limits.so
```

Note that this entry is typically not enabled in the `/etc/pam.d/su` PAM profile used by default by RStudio Server for R sessions. You should therefore either add it to the `/etc/pam.d/su` profile or create a custom profile or R sessions as described in [Creating a Custom Profile].



If you have created a custom profile for R sessions it's also possible to create a custom `limits.conf` that applies only to R sessions. You can do this by appending the path to the file to the `pam_limits.so` directive. For example:

```ini
session    required   pam_limits.so conf=/etc/rstudio/rsession-limits.conf
```

### Configuring Limits



