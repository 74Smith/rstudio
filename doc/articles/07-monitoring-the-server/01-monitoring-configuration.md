## Monitoring Configuration

RStudio Server monitors the use of resources (CPU, memory, etc.) on both a per-uesr and system wide basis. By default, monitoring data is written to a set of RRD ([http://oss.oetiker.ch/rrdtool/](http://oss.oetiker.ch/rrdtool/)) files and can be viewed using the [Administrative Dashboard]. 

The storage of system monitoring data requires about 20MB of disk space and the storage of user monitoring data requires about 3.5MB per user. This data is stored by default at `/var/lib/rstudio-server/monitor`. If you have a large number of users you may wish to specify an alternate volume for monitoring data. You can do this using the `monitor-data-path` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
monitor-data-path=/monitor-data
```

You also might wish to disabling monitoring with RRD entirely. You can do this using the `monitor-rrd-enabled` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
monitor-rrd-enabled=0
```

Note that changes to the configuration will not take effect until the server is restarted. 

