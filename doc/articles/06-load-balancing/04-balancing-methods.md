
## Balancing Methods

There are four methods available for balancing R sessions across a cluster. The most appropriate method is installation specific depends on the number of users and type of workloads they create.

### Sessions

The default balancing method is `sessions`, which attempts to evenly distribute R sessions across the nodes of the cluster:

```ini
[config]
balancer = sessions
```

This method will allocate new R sessions to the node with the least number of active R sessions. This is a good choice if you expect that users will for the most part have similar resource requirements.

### System Load

The `system-load` balancing method distributes sessions based on the active workload of available nodes:

```ini
[config]
balancer = system-load
```

The metric used to establish active workload is the 5-minute [load average](http://en.wikipedia.org/wiki/Load_\(computing\)). This is a good choice if you expect widely disparate CPU workloads (either by user or by task) and want to ensure that machines with high CPU utilization don't receive new sessions.

### User Hash

The `user-hash` balancing method attempts to distribute load evenly and consistently across nodes by hashing the username of clients:

```ini
[config]
balancer = user-hash
```

The hashing algorithm used is [CityHash](http://en.wikipedia.org/wiki/CityHash), which will produce a relatively even distribution of users to nodes. This is a good choice if you want the assignment of users/sessions to nodes to be stable.

### Custom

The `custom` balancing method calls out to external script to make load balancing decisions:

```ini
[config]
balancer = custom
```

When `custom` is specified, RStudio Server will execute the following script when it needs to make a choice about which node to start a new session on:

```bash
/usr/lib/rstudio-server/bin/rserver-balancer
```

This script will be passed two environment variables:

`RSTUDIO_USERNAME` --- The user on behalf or which the new R session is being created.

`RSTUDIO_NODES` --- Comma separated list of the IP address and port of available nodes.

The script should return the node to start the new session on using it's standard output. Note that the format of the returned node should be identical to it's format as passed to the script (i.e. include the IP address and port).










