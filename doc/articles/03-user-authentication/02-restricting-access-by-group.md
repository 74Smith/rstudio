## Restricting Access by Group

You can specify that only users of certain groups are allowed to access RStudio Server. To do this you use the `auth-required-user-group` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
auth-required-user-group=rstudio-users
```

You can specify a single group as the above example does or a comma-delimited list of groups. For example:

*/etc/rstudio/rserver.conf*

```ini
auth-required-user-group=analysts,admins,rstudio-users
```

Note that this change will not take effect until the server is restarted. 

### Creating and Managing Group Membership

To create a new group you use the `groupadd` command:

```bash
$ sudo groupadd <groupname>
```

To add a user to an existing group you use the `usermod` command:

```bash
$ sudo usermod -a -G <groupname> <username>
```

Note that it's critical that you include the `-a` flag as that indicates that the group should be added to the user rather than replace the user's group list in it's entirety.

