# Local Job Launcher Plugin
The Local Job Launcher Plugin provides the capability to launch executables on the local machine (same machine that the Launcher is running on). It also provides the capability of running arbitrary PAM profiles. All of the sandboxing capability is provided via `rsandbox`.

## Configuration Options

A configuration file can be used to override any configuration options. Note that the default values come from the Job Launcher itself, and it is recommended you do not change any of them unless you know what you're doing!
**/etc/rstudio/launcher.local.conf** 

Config Option | Description | Required (Y/N) | Default Value
--- | --- | --- | ---
server-user | User to run the executable as. The plugin should be started as root, and will lower its privilege to this user for normal execution. | **N** | rstudio-server
thread-pool-size | Size of the thread pools used by the launcher | **N** | Number of CPUs * 2
enable-debug-logging | Enables/disables verbose debug logging. Can be 1 (enabled) or 0 (disabled) | **N** | 0
scratch-path | Scratch directory where the launcher and its plugins write temporary state | **N** | /var/lib/rstudio-launcher
job-expiry-hours | Number of hours before completed jobs are removed from the system | **N** | 24
save-unspecified-output | Enables/disables saving of stdout/stderr that was not specified in submitted jobs. This will allow users to view their output even if they do not explicitly save it, at the cost of disk space. | **N** | 1
rsandbox-path | Location of `rsandbox` executable. | **N** | /usr/lib/rstudio-server/bin/rsandbox
unprivileged-mode | Enables/disabled unprivileged mode, which allows running without root, but disallows special features like sandboxing and mounting, and running processes as other users. | **N** | 0

## Plugin Specific Job Configuration

Each plugin can expose its own configuration overrides for submitting jobs that pertain to just that cluster type. 

The Local Launcher Plugin allows you to specify a PAM profile to run when a job is submitted and the user's password that should be used for authentication.

For example, the following would be added to the submitted job payload:

```
"config": [ 
{
   "name": "pamProfile",
   "value": "MyPamProfile"
},
{
   "name": "encryptedPassword",
   "value": <encrypted password>
},
{
   "name": "initializationVector",
   "value": <At least 8 bytes of randomly generated text in base-64 encoded format>
}
]
```

The **pamProfile** field is simply the name of the PAM profile you wish to authenticate against. 

The **encryptedPassword** field is the user's password encrypted in the following manner:

```c
iv = random() // at least 8 bytes
encryptedPassword = aes_128_cbc(password, secure-cookie-key, iv)
```

The **initializationVector** field is simply the initialization vector randomly generated in the encryption step, base-64 encoded.
