## Kerberos

You can use PAM sessions to arrange for [Kerberos](https://en.wikipedia.org/wiki/Kerberos_\(protocol\)) tickets to be made available for use by R sessions. This is accomplished using the [pam_krb5](http://www.eyrie.org/~eagle/software/pam-krb5/pam-krb5.html) PAM module. Note that you may need to install this module separately depending on which Linux distribution/version you are running.

### Configuration

**NOTE**: You should be sure to understand the previous section on [PAM Sessions] before attempting to modify your configuration to support Kerberos.

The following are simple examples of the `pam_krb5` configuration directives you would need to add to your RStudio PAM configuration files. Note that `pam_krb5` supports a large number of options, some of which may be required to get Kerberos working correctly in your environment. You should consult the [pam_krb5 documentation](http://www.eyrie.org/~eagle/software/pam-krb5/pam-krb5.html) before proceeding to ensure you've specified all options correctly.

The main PAM profile for RStudio should be modified to include the following `pam_krb5` directives:

*/etc/pam.d/rstudio*

```ini
auth       sufficient     pam_krb5.so debug
account    required       pam_krb5.so debug
session    requisite      pam_krb5.so debug
```

In addition to modifying the main PAM profile, you will also need to create a custom PAM session profile for RStudio (as described in [Creating a Custom Profile]). This needs to include the appropriate `pam_krb5` directives based on your local Kerberos configuration. For example:

*/etc/pam.d/rstudio-session*

```ini
auth        required      pam_krb5.so debug
account     [default=bad success=ok user_unknown=ignore] pam_krb5.so debug
password    sufficient    pam_krb5.so use_authtok debug
session     requisite     pam_krb5.so debug
```

Note that typically when you create a custom PAM session profile you include the `auth sufficient pam_rootok.so` directive. However, in the case of configuring for Kerberos authentication you do not want this directive, rather you need to specify that authentication is done by Kerberos using an explicit password as illustrated in the above example.

To ensure that the custom PAM session profile is used by RStudio Server and that PAM passwords are correctly forwarded to `pam_krb5` you'll also need to add the following entries to the `rserver.conf` config file:

*/etc/rstudio/rserver.conf*

```ini
auth-pam-sessions-profile=rstudio-session 
auth-pam-sessions-use-password=1
```

Some additional notes regarding configuration:

- The `debug` action in the PAM profiles is not required however we recommend adding it as it makes troubleshooting much more straightforward.

- The examples above are not *complete* examples of the contents of the PAM profiles but rather illustrations of the `pam_krb5` entries that need to be present. Your local environment may have many additional entries which you should ensure are also included as necessary.

You should be sure to suspend active R sessions and to restart RStudio Server after making configuration changes to ensure that the new settings are being used. You can do this as follows:

```bash
sudo rstudio-server force-suspend-all
sudo rstudio-server restart
```

### Testing and Troubleshooting

After making the required configuration changes you should test your updated PAM configuration in isolation from RStudio Server using the `pamtester` utility as described in [Diagnosing PAM Authentication Problems]. The following command will test both authentication as well as issuing of Kerberos tickets:

```bash
sudo /usr/lib/rstudio-server/bin/pamtester --verbose \
  rstudio-session <user> authenticate setcred open_session
```

Note that you should substitute an actual local username for the `<user>` part of the command line.

The specifics of both PAM configuration and Kerberos configuration can vary substantially by environment. As a result correct configuration likely requires additional entries and options which this guide isn't able to cover. Please refer to the documentation linked to in [PAM Resources] as well as the [pam_krb5](http://www.eyrie.org/~eagle/software/pam-krb5/pam-krb5.html) for additional details.




