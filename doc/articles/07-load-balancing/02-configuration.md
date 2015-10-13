## Configuration

### Requirements

There are several requirements for nodes within RStudio clusters:

1. All nodes must run the same version of RStudio Server Pro.

2. Server configurations (i.e. contents of the `/etc/rstudio` directory) must be identical.

3. User accounts must be accessible from each node and usernames and user ids must be identical on all nodes.

4. User home directories must be accessible via **shared storage** (e.g.
   all nodes mounting the same NFS volume).
   
5. The shared storage (e.g. NFS) must support file locking. If you are unsure about this see the [File Locking] section below for details on how to test your configuration for the required capabilities.

6. To use the [Project Sharing] feature in a load balanced configuration an explicit server-wide shared storage path must be defined. This path needs to meet the same file locking requirements described above). See the [Shared Storage] section for additional details.

### Defining Nodes

To define a cluster node, two configuration files need to be provided:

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

The secure cookie key is simply a unique value (in this case a UUID). Note that this file must have user read/write file permissions (i.e. 0600) to protect its contents from other users. You can create a secure cookie key using the `uuid` utility as follows:

```bash
sudo sh -c "echo `uuid` > /etc/rstudio/secure-cookie-key"
sudo chmod 0600 /etc/rstudio/secure-cookie-key
```

In addition, an explicit server-wide shared storage path must be defined (this is used for inter-node synchronization). This path is defined in the `/etc/rstudio/rserver.conf` file. For example:

*/etc/rstudio/rserver.conf*

```ini
server-shared-storage-path=/shared/rstudio-server/shared-storage
```

For convenience, this path will often be located on the same volume used for shared home directory storage (e.g. at path `/home/rstudio-server/shared-storage`).

### File Locking

In order to synchronize the creation of sessions across multiple nodes RStudio Server uses the advisory file locking capabilities of the Posix [fctrl](http://pubs.opengroup.org/onlinepubs/009695399/functions/fcntl.html) function. It's therefore critical that the shared storage you use for user home directories support file locking (note that NFS file servers do support file locking via the [lockd](http://docstore.mik.ua/orelly/networking_2ndEd/nfs/ch07_05.htm) daemon).

#### Testing Utility

RStudio Server includes a `locktester` utility which you can use to verify that the requisite locking capabilities are available and working correctly. To use the `locktester` you should login (e.g. via SSH or telnet) to at least two nodes using the same user account and then invoke the utility from both sessions as follows:

```bash
$ /usr/lib/rstudio-server/bin/locktester
```

The first node you execute the utility from should print the following message:

```ini
*** File Lock Acquired ***
```

After the message is printed the process will pause so that it can retain the lock (you can cause it to release the lock by interrupting it e.g. via Ctrl+C).

The second and subsequent nodes you execute the utility from should print the following message:

```ini
Unable to Acquire File Lock
```

If you interrupt the first node (e.g. via Ctrl+C) the lock will be released and you can then acquire it from the other nodes.

If either of the following occurs then there is an issue with file locking capabilities (or configuration) that should be addressed prior to using load balancing:

1) All nodes successfully acquire the file lock (i.e. more than one node can hold it concurrently).
2) No nodes are able to acquire the file lock.

If either of the above conditions hold then RStudio won't be able to correctly synchronize the creation of R sessions throughout the cluster (potentially resulting in duplicate sessions and lost data due to sessions overwriting each others state).



### Managing Nodes

#### Starting Up

After creating your configuration files you should ensure that these files (along with all other configuration defined in `/etc/rstudio`) are copied to all nodes in the cluster. Assuming that the server is already installed and running on each node, you can then apply the load balancing configuration by restarting the server:

```bash
sudo rstudio-server restart
```

#### Current Status

Once the cluster is running you can inspect it's state (which sessions are running where) using the load balancing status HTTP endpoint. For example:

```bash
curl http://localhost/load-balancer/status
```

Note that the status endpoint is accessed using localhost rather than an external IP address. This is because this endpoint is IP restricted to only be accessible within the cluster, so needs to be accessed directly from one of the nodes.


#### Adding and Removing Nodes

To temporarily remove a node from the cluster you can simply stop it:

```bash
sudo rstudio-server stop
```

R sessions running on that node will be automatically moved to another active node. To restore the node you can simply start it back up again:

```bash
sudo rstudio-server start
```

Note that adding and removing nodes does not require changing the list of defined nodes in `/etc/rstudio/load-balancer` (traffic is automatically routed around nodes not currently running).


### Troubleshooting

If users are having difficulty accessing RStudio Server in a load balanced configuration it's likely due to one of the load balancing requirements not being satisfied. This section describes several scenarios where a failure due to unsatisfied requirements might occur.

#### User Accounts Not Synchronized

One of the load balancing requirements is that user accounts must be accessible from each node and usernames and user ids must be identical on all nodes. If a user has the same username but *different* user ids on different nodes then permissions problems will result when the same user attempts to access shared storage using different user-ids.

You can determine the ID for a given username via the `id` command. For example:

```bash
id -u jsmith
```

#### NFS Volume Mounting Problems

If NFS volumes containing shared storage are unmounted during an RStudio session that session will become unreachable. Furthermore, unmounting can cause loss or corruption of file locks (see section below). If you are having problems related to accessing user directories then fully resetting the connections between RStudio nodes and NFS will often resolve them. To perform a full reset:

1) Stop RStudio Server on all nodes (`sudo rstudio-server stop`).

2) Fully unmount the NFS volume from all nodes.

3) Remount the NFS volume on all nodes.

4) Restart RStudio Server on all nodes (`sudo rstudio-server start`).

#### File Locking Problems

Shared user storage (e.g. NFS) must support file locking so that RStudio Server can synchronize access to sessions across the various nodes in the cluster. You can verify that file locking is working correctly by following the instructions in the [File Locking] section above.

It's possible in some circumstances for NFS volumes to lose their file locking state (e.g. if one of them is unmounted during use). Fully unmounting and remounting NFS volumes from each node (as described in [NFS Volume Mounting Problems] above) should resolve these issues.









