## Configuration

### Requirements

There are three main requirements for nodes within RStudio clusters:

1. All nodes must run the same version of RStudio Server Pro.

2. Server configurations (i.e. contents of the `/etc/rstudio` directory) must be identical.

3. User accounts and home directories must be accessible from each node.

Note that user accounts and home directories need not be created in advance on all machines. Rather, users can be provisioned dynamically from a directory service (e.g. ActiveDirectory) and home directories mounted from a network share (e.g. NFS). See the documentation on [PAM Sessions] for additional details.

### Defining Nodes

To define a cluster node, two additional configuration files need to be added:

```bash
/etc/rstudio/load-balancer
/etc/rstudio/secure-cookie-key
```

The first of these defines the available nodes and load balancing strategy. The second defines a shared key used for signing cookies (in single node configurations this key is generated automatically, however with multiple nodes explicit coordination is required).

For example, to define a cluster with two nodes that load balances based the number of actively running R sessions you could use the following configuration:

**/etc/rstudio/load-balancer**

```bash
[config]

balancer = sessions

[nodes]

server1.example.com
server2.example.com
```

**/etc/rstudio/secure-cookie-key**

```bash
a55e5dc0-d6ae-11e3-9334-000c29635f71
```

The secure cookie key is simply a unique value (in this case a UUID). Note that this file must have user read/write file permissions (i.e. 0600) to protect it's contents from other users. You can create a secure cookie key using the `uuid` utility as follows:

```bash
sudo sh -c "echo `uuid` > /etc/rstudio/secure-cookie-key"
sudo chmod 0600 /etc/rstudio/secure-cookie-key
```

### Managing Nodes

#### Starting Up

After creating your configuration files you should ensure that these files (along with all other configuration defined in `/etc/rstudio`) are copied to all nodes in the cluster. Assuming that the server is already installed and running on each nodes, you can then apply the load balancing configuration by restarting the service:

```bash
sudo rstudio-server restart
```

#### Current Status

Once the cluster is running you can inspect it's state (which sessions are running where) using the load balancing status HTTP endpoint. For example:

```bash
curl http://localhost/load-balancer/status
```

Note that the status endpoint was accessed using localhost rather than an external IP address. This is because this endpoint is IP restricted to only be accessible within the cluster, so needs to be accessed directly from one of the nodes.


#### Adding and Removing Nodes

To temporarily remove a node from the cluster you can just stop it:

```bash
sudo rstudio-server stop
```

R sessions running on that node will be automatically moved to another active nodes. To restore the node you can just start it back up again:

```bash
sudo rstudio-server start
```

Note that adding and removing nodes does not require changing the list of defined nodes in `/etc/rstudio/load-balancer` (traffic is automatically routed around nodes not currently online).







