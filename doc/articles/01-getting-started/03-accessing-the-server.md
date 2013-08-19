## Accessing the Server

By default RStudio Server runs on port 8787 and accepts connections from all remote clients. After installation you should therefore be able to navigate a web browser to the following address to access the server:

```html
http://<server-ip>:8787
```

RStudio will prompt for a username and password, and will authenticate access using the PAM authentication scheme configured for the server. Some notes related to user authentication:

- RStudio Server will not permit logins by system users (those with ids < 100).
- By default on Debian/Ubuntu the system default PAM profile (`/etc/pam.d/other`) will be used (this can be customized by creating an RStudio PAM profile at `/etc/pam.d/rstudio`)
- By default on RedHat/CentOS an RStudio PAM profile (`/etc/pam.d/rstudio`) that authenticates using the system username/password database will be used (this can be customized by editing the profile as appropriate)
- User credentials are encrypted using RSA as they travel over the network.

If you are unable to access the server after installation, you should run the verify-installation command to output additional diagnostics:

```bash
$ sudo rstudio-server verify-installation
```



