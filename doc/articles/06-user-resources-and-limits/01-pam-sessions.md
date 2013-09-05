## PAM Sessions

RStudio Server Professional uses PAM (Pluggable Authentication Modules) for both user authentication as well to establish the resources available for R sessions. Binding resources (and limits on their use) to R sessions is accomplished by calling the PAM session API. This section explains how to configure and customize PAM sessions with RStudio Server. 

### Session Profile

For PAM authentication RStudio Server uses the either the `/etc/pam.d/other` profile (Debian/Ubuntu) or `/etc/pam.d/rstudio` profile (RedHat/CentOS). However, for launching R sessions a different PAM profile is used. This is because the launching of R sessions may not coincide with authentication (e.g. returning to the site with login credentials cached in a cookie or resuming a suspended session). Therefore, the PAM directive that enables authentication with `root` privilege only (`auth sufficient pam_rootok.so`) needs to be present in the PAM profile.

The behavior that RStudio Server requires is essentially same as that of the `su` command (impersonation of a user without a password). Therefore by default RStudio Server uses the `/etc/pam.d/su` profile for running R sessions. 

#### Creating a Custom Profile

The `/etc/pam.d/su` profile has different default behavior depending upon your version of Linux and local configuration. Depending upon what type of behavior you want associated with R sessions (e.g. mounting of disks, setting of environment variables, enforcing of resource limits, etc.) you'll likely want to create a custom profile for R sessions. For example, if you wanted to use a profile named `rstudio-session` you would add this to the configuration file:

*/etc/rstudio/rserver.conf*

```ini
auth-pam-sessions-profile=rstudio-session
```

Here is in turn what the custom profile might contain in order to enable a few common features of PAM sessions (this is based on a modified version of the default `su` profile on Ubuntu):

*/etc/pam.d/rstudio-session*

```ini
# This allows root to su without passwords (this is required)
auth       sufficient pam_rootok.so

# This module parses environment configuration file(s)
# and also allows you to use an extended config
# file /etc/security/pam_env.conf.
# parsing /etc/environment needs "readenv=1"
session    required   pam_env.so readenv=1

# Locale variables are also kept into /etc/default/locale in etch
# reading this file *in addition to /etc/environment* does not hurt
session    required   pam_env.so readenv=1 envfile=/etc/default/locale

# Enforces user limits defined in /etc/security/limits.conf
session    required   pam_limits.so

# The standard Unix authentication modules
@include common-auth
@include common-account
@include common-session
```

The above serves as a good default session profile for RStudio. If you want to learn more about PAM profile configuration the following are good resources:

- [http://www.linux-pam.org/Linux-PAM-html/Linux-PAM_SAG.html](http://www.linux-pam.org/Linux-PAM-html/Linux-PAM_SAG.html)
- [http://linux.die.net/man/8/pam.d](http://linux.die.net/man/8/pam.d)
- [http://www.linuxjournal.com/article/2120](http://www.linuxjournal.com/article/2120)
- [http://www.informit.com/articles/article.aspx?p=20968](http://www.informit.com/articles/article.aspx?p=20968)

### Disabling PAM Sessions

If you don't want RStudio Server to utilize PAM sessions you can disable this feature using the `auth-pam-sessions-enabled` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
auth-pam-sessions-enabled=0
```
