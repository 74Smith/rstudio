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

Once you've configuired RStudio Server to enforce user limits via the `pam_limits.so` you need to update the limits configuration file to reflect the limits you want enforced. 

Limits configuration files are very flexible and can specify limits for all users, users of a particular group, or individual users. Several of the more useful limits for R sessions include:
                 
-----------------|-------------------------
**priority**     | Priority to run user processes with ("nice")
**as**           | Address space limit (kilobytes)
**nproc**        | Maximum number of processes
**cpu**          | Maximum total CPU time (minutes)
**nofile**       | Number of open files

It's strongly recommended that if you want to enforce limits for RStudio Server you define a limits configuration file specifically for R sessions (as described in the section above). Here's an example configuration file that sets global default limits and then allows additional memory and increased process priority for the "poweruser" group:

*/etc/rstudio/rsession-limits.conf*

```ini
*             hard    nproc       200
*             hard    nofile      2048
*             hard    as          2048000
@poweruser    hard    as          4096000
@poweruser    hard    priority    -10
```

Full documentation on the format of limit configuration files can be found here: [http://linux.die.net/man/5/limits.conf](http://linux.die.net/man/5/limits.conf)









