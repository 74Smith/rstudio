## PAM Sessions

RStudio Sever Professional uses PAM (Pluggable Authentication Modules) for both user authentication as well to establish the resources available for R sessions. Binding resources (and limits on their use) to R sessions is accomplished by calling the PAM session API. This section explains how to configure and customize PAM sessions with RStudio Server. 

### Sessions Profile

*/etc/rstudio/rserver.conf*

```ini
auth-pam-sessions-profile=rstudio-sessions
```


### Disabling PAM Sessions

If you don't want RStudio Server to utilize PAM sessions you can disable this feature using the `auth-pam-sessions-enabled` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
auth-pam-sessions-enabled=0
```



```
--auth-pam-sessions-enabled arg (=1)  call the PAM session api
--auth-pam-sessions-profile arg (=su) profile to use for PAM sessions
```

