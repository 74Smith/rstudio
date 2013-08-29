## Administrative Dashboard

RStudio Server includes an administrative dashboard with the following features:

1) Monitoring of active sessions and their CPU and memory utilization;
2) The ability to suspend, forcibly terminate, or assume control of any active session;
3) Historical usage data for individual server users (session time, memory, CPU, logs);
4) Historical server statistics (CPU, memory, active sessions, system load); and
5) Searchable server log (view all messages or just those for individual users)

The dashboard can be an invaluable tool in understanding server usage and capacity as well as to diagnose and resolve problems.

### Enabling the Dashboard

The administrative dashboard is accessed at the following URL:

```html
http://<server-address>/admin
````

The administrative dashboard is disabled by default. To enable it you set the `admin-enabled` option. You can also specify that only users of certain group have access to the dashboard using the `admin-group` option. For example:

*/etc/rstudio/rserver.conf*

```ini
admin-enabled=1
admin-group=rstudio-admins
```

Note that changes to the configuration will not take effect until the server is restarted. 

### Administrator Superusers

You can further designate a certain user or group of users as administrative "superusers". Superusers have the following additional privileges:

1) Suspend or terminate active sessions
2) Assume control of active sessions (e.g. for troubleshooting)
3) Login to RStudio as any other server user

Administrative superusers do not have root privilege on the system, but rather have a narrow set of delegated privileges that are useful in managing and supporting the server. You can define the users with this privilege using the `admin-superuser-group` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
admin-superuser-group=rstudio-superuser-admins
```
Changes to the configuration will not take effect until the server is restarted. 

#### Google Accounts Restrictions

Note that the ability to login as other users and assume control of existing sessions is not available if you are authenticating with [Google Accounts]. This is because Google authentication uses a different user-identity mechanism which isn't compatible with the way that user session impersonation is implemented.

