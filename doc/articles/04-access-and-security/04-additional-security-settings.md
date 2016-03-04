## Server Permissions 

### Server Account

RStudio Server runs as the system root user during startup and then drops this privilege and runs as a more restricted user. RStudio Server then re-assumes root privilege for a brief instant when creating R sessions on behalf of users (the server needs to call `setresuid` when creating the R session, and this call requires root privilege). 

The user account that RStudio Server runs under in the normal course of operations is `rstudio-server`. This account is automatically added to the system during installation and is created as a system rather than end user account (i.e. the `--system` flag is passed to `useradd`).

#### Alternate Server Account

You can configure RStudio Server so that it will run from an alternate account with the following steps:

1. Recursively delete the `/var/log/rstudio-server` and `/var/lib/rstudio-server` directories (they contain files and directories owned by the default rstudio server user)
2. Create a new system user (if the one you want to use doesn't already exist)
3. Assign this user to the `server-user` option in the `/etc/rstudio/rserver.conf` configuration file (see example below)
4. Restart RStudio Server

Note that the removal of the `/var/*/rstudio-server` directories will reset any already stored metrics and log files.

For example, to shutdown the server, cleanup files owned by the previous rstudio user, and create a new system user named `rs-user` you'd use the following commands:

```bash
sudo rstudio-server stop
sudo rm -rf /var/log/rstudio-server
sudo rm -rf /var/log/rstudio-server
sudo useradd --system rs-user
```

Then'd edit the `/etc/rstudio/rserver.conf` configuration file as follows:

*/etc/rstudio/rserver.conf*

```ini
server-user=rs-user
```

Finally, restart RStudio Server to begin running under the new user:

```bash
sudo rstudio-server start
```

### AppArmor

On Debian and Ubuntu systems the RStudio Server process runs under an AppArmor profile (you can find more information about AppArmor here: [http://en.wikipedia.org/wiki/AppArmor](http://en.wikipedia.org/wiki/AppArmor)).

If AppArmor is causing problems in your configuration you can disable it using the `server-app-armor-enabled` option. For example:

*/etc/rstudio/rserver.conf*

```ini
server-app-armor-enabled=0
```

Note that there aren't known scenarios where the RStudio Server AppArmor profile causes problems so it's unlikely that you'll ever need to modify this setting. Note also that this setting will not take effect until the server is restarted.




