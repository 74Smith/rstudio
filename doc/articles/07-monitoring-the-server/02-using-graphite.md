## Using Graphite

If you are managing several servers it might be convenient to send server monitoring data to a centeralized database and graphing facility as opposed to local RRD files. You can do this by configuring the server to send monitoring data to Graphite. This can be done in addition to or entirely in place of RRD.

You can find more information on Graphite here: [http://graphite.wikidot.com/](http://graphite.wikidot.com/).

There are three settings that control interaction with Graphite:

------------------------------|-------------------------
**monitor-graphite-enabled**  | Write monitoring data to Graphite (defaults to `0`)
**monitor-graphite-host**     | Host running Graphite (defaults to `127.0.0.1`)
**monitor-graphite-port**     | Port Graphite is listending on (defaults to `2003`)

For example, to enable Graphite monitoring on a remote host with the default Graphite port you would use these settings:

*/etc/rstudio/rserver.conf*

```ini
monitor-graphite-enabled=1
monitor-graphite-host=134.47.22.6
```

Note that changes to the configuration will not take effect until the server is restarted. 

