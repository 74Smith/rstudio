## PAM Authentication

RStudio Server Professional Edition authenticates users via the Linux standard PAM (Pluggable authentication module) API. PAM is typically configured by default to authenticate against the system user database (`/etc/passwd`) however it can also be configured to authenticate against a wide variety of other systems including ActiveDirectory and LDAP.

The section describes the PAM configuration used for authentication by default after installation. Note that PAM can be used for both authentication as well as to tailor the environment for user sessions (PAM sessions). This section describes only authentication, see the *User Environments and Resource Limits* chapter for details on how RStudio Server can be configured to use PAM sessions.

### PAM Basics

PAM profiles are are located in the `/etc/pam.d` directory. Each application can have their own profile, and there is also a default profile used for applications without one (the default profile is handled differently depending on which version of Linux you are running).

To learn more about PAM and the many options and modules available for it see the following links:

- [http://en.wikipedia.org/wiki/Pluggable_authentication_module](http://en.wikipedia.org/wiki/Pluggable_authentication_module)
- [http://www.centos.org/docs/5/html/Deployment_Guide-en-US/ch-pam.html](http://www.centos.org/docs/5/html/Deployment_Guide-en-US/ch-pam.html)
- [http://tldp.org/HOWTO/User-Authentication-HOWTO/x115.html](http://tldp.org/HOWTO/User-Authentication-HOWTO/x115.html)
- [http://linux.die.net/man/8/pam](http://linux.die.net/man/8/pam)


### Default PAM Configuration

**Debian/Ubuntu**

On Debian and Ubuntu systems RStudio Server does not provide an RStudio specific PAM configuration file. As a result, RStudio Server uses the `/etc/pam.d/other` profile, which by default inherits from a set of common configuration files:

*/etc/pam.d/other*

```css
  @include common-auth
  @include common-account
  @include common-password
  @include common-session
```

If the `/etc/pam.d/other` profile configuration reflect the authentication system and policies that you'd like RStudio Server to use then no further configuration is required. If you want to create a custom PAM profile for RStudio you would create a file named `/etc/pam.d/rstudio` and specify whatever settings are appropriate. 

**RedHat/CentOS**

On RedHat and CentOS systems applications without their own PAM profiles are denied access by default. Therefore to ensure that RStudio is running and available after installation a default PAM profile is installed at `/etc/pam.d/rstudio`. This profile is configured to require a user-id greator than 500 and to authenticate users against local system accounts:

*/etc/pam.d/rstudio*

```bash
auth      requisite      pam_succeed_if.so uid >= 500 quiet
auth      required       pam_unix.so nodelay
account   required       pam_unix.so
```

This default PAM profile may not reflect the authentication behavior that you want for RStudio Server. In that case, some customization may be required. If you've already set up another PAM profile (e.g. `/etc/pam.d/login`) with the desired behavior then it may be enough to simply copy that profile over the RStudio one. For example:

```bash
$ sudo cp /etc/pam.d/login /etc/pam.d/rstudio
```

### Restricting Access by Group

You can specify that only users of a certain group are allowed to access RStudio Server. To do this you use the `auth-required-user-group` option. For example:

*/etc/rstudio/rserver.conf*

```ini
auth-required-user-group=rstudio-users
```

Note that this change will not take effect until the server is restarted. 

### Diagnosing PAM Authentication Problems

If you are unable to login to RStudio Server there may be an underlying problem with the PAM configuration. The best way to diagnose PAM configuration problems is to use the `pamtester` utility (which is bundled with RStudio Server). Using `pamtester` enables you to test authentication in an isolated environment as well as to see much more detailed diagnostics.

The `pamtester` utility is located at `/usr/lib/rstudio-server/bin/pamtester`. To invoke it you pass several arguments indicating the PAM profile to test, the user to test for, and whether you want verbose output. For example:

```bash
/usr/lib/rstudio-server/bin/pamtester --verbose rstudio <username> authenticate
```

You can find more detailed documentation on using `pamtester` here: [http://linux.die.net/man/1/pamtester](http://linux.die.net/man/1/pamtester).



