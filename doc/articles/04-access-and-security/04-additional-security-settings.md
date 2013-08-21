## Additional Security Settings

### Server Account

RStudio Server runs as the system root user during startup and then drops this privilege and runs as a more restricted user. RStudio Server then re-assumes root privilege for a brief instant when creating R sessions on behalf of users (the server needs to call `setresuid` when creating the R session, and this call requires root privilege). 

The user account that RStudio Server runs as in the normal course of operations is `rstudio-server`. This account is added to the system during installation and is created as a system rather than end user account (i.e. the `--system` flag is passed to `useradd`).

If you want to change the account that RStudio Server runs as you can do so with the `server-user` option. For example:

*/etc/rstudio/rserver.conf*

```ini
server-user=rs-user
```

Note that this setting will not take effect until the server is restarted.

### AppArmor

On Debian and Ubuntu systems the RStudio Server process runs under an AppAprmor profile (you can find more information about AppAprmor here: [http://en.wikipedia.org/wiki/AppArmor](http://en.wikipedia.org/wiki/AppArmor)).

If AppArmor is causing problems in your configuration you can disable it using the `server-app-armor-enabled` option. For example:

*/etc/rstudio/rserver.conf*

```ini
server-app-armor-enabled=0
```

Note that there aren't known scenarios where the RStudio Server AppAprmor profile causes problems so it's unlikely that you'll ever need to modify this setting. Note also that this setting will not take effect until the server is restarted.




