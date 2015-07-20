## Monitoring Configuration

### System and Per-User Resources

RStudio Server monitors the use of resources (CPU, memory, etc.) on both a per-user and system wide basis. By default, monitoring data is written to a set of RRD ([http://oss.oetiker.ch/rrdtool/](http://oss.oetiker.ch/rrdtool/)) files and can be viewed using the [Administrative Dashboard]. 

The storage of system monitoring data requires about 20MB of disk space and the storage of user monitoring data requires about 3.5MB per user. This data is stored by default at `/var/lib/rstudio-server/monitor`. If you have a large number of users you may wish to specify an alternate volume for monitoring data. You can do this using the `monitor-data-path` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
monitor-data-path=/monitor-data
```

You also might wish to disable monitoring with RRD entirely. You can do this using the `monitor-rrd-enabled` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
monitor-rrd-enabled=0
```

Note that changes to the configuration will not take effect until the server is restarted. 

### Command Auditing

RStudio Server can also be optionally configured to audit all user commands by writing them to a central location (the `commands` sub directory of the monitor data path discussed in the previous section). This feature can be enabled using the `monitor-audit-commands` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
monitor-audit-commands=1
```

The commands entered by each user are written into individual files within the commands data directory (by default `/var/lib/rstudio-server/monitor`). Commands are written one per line with a prefix that includes the timestamp (in milliseconds since the epoch) and a colon (':'). For example:

```
1435585090339:plot(cars)
1435585091675:summary(cars)
```

Note that all commands are stored and there is no automatic rotation of the command log files as they get larger. Depending on the number of users and their activity level this means that you should either create a scheduled (e.g. cron) job to periodically move the files off the server onto auxiliary storage and/or ensure that the volume they are stored on has sufficient capacity.



