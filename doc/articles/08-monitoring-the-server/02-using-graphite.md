## Using Graphite

If you are managing several servers it might be convenient to send server monitoring data to a centralized database and graphing facility as opposed to local RRD files. You can do this by configuring the server to send monitoring data to [Graphite](http://graphite.wikidot.com/) (or any other engine compatible with the Carbon protocol). This can be done in addition to or entirely in place of RRD.

There are four settings that control interaction with Graphite:

-------------------------------|-------------------------
**monitor-graphite-enabled**   | Write monitoring data to Graphite (defaults to `0`)
**monitor-graphite-host**      | Host running Graphite (defaults to `127.0.0.1`)
**monitor-graphite-port**      | Port Graphite is listening on (defaults to `2003`)
**monitor-graphite-client-id** | Client ID for sender (defaults to hostname)

For example, to enable Graphite monitoring on a remote host with the default Graphite port you would use these settings:

*/etc/rstudio/rserver.conf*

```ini
monitor-graphite-enabled=1
monitor-graphite-host=134.47.22.6
```

If you are using a service like hostedgraphite.com that requires that you provide an API key as part of reporting metrics you can use the `monitor-graphite-client-id` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
monitor-graphite-enabled=1
monitor-graphite-host=carbon.hostedgraphite.com
monitor-graphite-client-id=490662a4-1d8c-11e5-b06d-000c298f3d04
```

Note that changes to the configuration will not take effect until the server is restarted. 

