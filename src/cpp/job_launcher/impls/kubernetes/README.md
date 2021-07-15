# Kubernetes Job Launcher Plugin
The Kubernetes Job Launcher Plugin provides the capability to launch executables on a Kubernetes cluster.

## Configuration Options

A configuration file can be used to override any configuration options. Note that the default values come from the Job Launcher itself, and it is recommended you do not change any of them unless you know what you're doing!
**/etc/rstudio/launcher.kubernetes.conf** 

Config Option | Description | Required (Y/N) | Default Value
--- | --- | --- | ---
server-user | User to run the executable as. The plugin should be started as root, and will lower its privilege to this user for normal execution. | **N** | rstudio-server
thread-pool-size | Size of the thread pools used by the launcher | **N** | Number of CPUs * 2
enable-debug-logging | Enables/disables verbose debug logging. Can be 1 (enabled) or 0 (disabled) | **N** | 0
scratch-path | Scratch directory where the launcher and its plugins write temporary state | **N** | /var/lib/rstudio-launcher
job-expiry-hours | Number of hours before completed jobs are removed from the system | **N** | 24
api-url | The Kubernetes API base URL. This can be an HTTP or HTTPS URL. The URL should be up to, but not including the /api endpoint. | **Y** | Example: https://192.168.99.100:8443
auth-token | **Y** | The auth token for the `job-launcher` service account. This is used to authenticate with the Kubernetes API. |

## Plugin Specific Job Configuration

Each plugin can expose its own configuration overrides for submitting jobs that pertain to just that cluster type. 

At this time, the Kubernetes plugin exposes the ability to use Kubernetes secrets.

This can be used by adding the following config to the job:

```json
{
   "config": [{"name":"secret", "value":"[Name of Secret]:[Name of Secret Key]:[Env var]"}],
}
```

Note that the various fields are delimited by `:`.

The following is an example to load a Kubernetes secret named `mysecret` with the key `password` into the `$MYSECRET` environment variable:

```json
{
   "config": [{"name":"secret", "value":"mysecret:password:MYSECRET"}],
}
```

## Kubernetes Cluster Requirements

In order for the Kubernetes plugin to run correctly, the following assumptions about the Kubernetes cluster must be true:

* The Kubernetes API must be enabled and reachable from the machine running the Job Launcher. It must not be exposed via `kubectl proxy`, as that does not proxy websockets, which are required by the Kubernetes plugin.
* There must be a namespace named rstudio
* There must be a service account named `job-launcher` in the rstudio namespace
* The service account must have full cluster-admin privileges, provided by a rolebinding
* The cluster must have the metrics-server addon running and working properly to provide job resource utilization streaming.

## Setting Up Minikube

See the file minikube/run-minikube.sh for a sample script to set these options within a Kubernetes cluster.

To run a local Kubernetes cluster via minikube, run the minikube/run-minikube.sh script. The Kubernetes cluster must be up and running in order for the plugin to properly bootstrap.

Note that the plugin communicates with Kubernetes exclusively over HTTPS. To make this work, you must trust the minikube certificates on the machine running the plugin. Here's how to do this on an Ubuntu-based machine:

1. Copy `*.crt` from the `~/.minikube` folder (this folder is created on the host machine by minikube) to `/usr/local/share/ca-certificates/` on the machine running the Kubernetes plugin.
2. Run `sudo update-ca-certificates`.

