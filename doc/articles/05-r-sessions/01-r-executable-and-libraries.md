## R Executable and Libraries

### Locating R

RStudio Server uses the version of R pointed to by the output of the following command:

```bash
$ which R
```

The `which` command performs a search for the R executable using the system PATH. RStudio will therefore by default bind to the same version that is run when R is executed from a terminal.

For versions of R installed by system package managers this will be `/usr/bin/R`. For versions of R installed from source this will typically (but not always) be `/usr/local/bin/R`.

If RStudio is unable to locate R using which R, it will fall back to scanning explicitly for the R script in the `/usr/local/bin` and `/usr/bin` directories.

If you want to override which version of R is used then you can use the `rsession-which-r` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
rsession-which-r=/usr/local/bin/R
```

Note that this change will not take effect until the server is restarted. 

#### Using Multiple Versions of R

The section above describes how RStudio Server locates the global default version of R. It's also possible to specify alternate versions of R either by user or by group. The [User and Group Profiles] section describes this in more detail.

### Locating Shared Libraries

You can add elements to the default `LD_LIBRARY_PATH` for R sessions (as determined by the R `ldpaths` script) by adding an `rsession-ld-library-path` entry to the server config file. This might be useful for ensuring that packages can locate external library dependencies that aren't installed in the system standard library paths. For example:

*/etc/rstudio/rserver.conf*

```ini
rsession-ld-library-path=/opt/someapp/lib:/opt/anotherapp/lib
```

Note that this change will not take effect until the server is restarted.

### Customzing Session Launches

#### Profile Script Execution

RStudio Server launches R sessions under a bash login shell. This means that prior to the execution of the R session the bash shell will read and execute commands  from this file if it exists:

```bash
/etc/profile
```

After reading that file, it looks for the following files and reads and executes commands from the *first* one that exists and is readable (it's important to note that only one of these files will be read and executed):

```bash
~/.bash_profile
~/.bash_login
~/.profile
```

If you have further RStudio specific initialization logic (exporting environment variables, etc.) you can optionally create an R session specific profile script at:

```bash
/etc/rstudio/rsession-profile
```

If it exists this script will be executed prior to the bash shell that launches the R session. 

#### Environment Variables

R sessions inherit environment variables that are explicitly exported from the  profile scripts described above. It's also possible to append paths to the `LD_LIBRARY_PATH` environment variable using the `rsession-ld-library-path` option (see previous section for details).

Another source of environment variables are PAM sessions. On Debian/Ubuntu systems, the default PAM profile run by RStudio Server includes the environment variables defined in `/etc/security/pam_env.conf` and `/etc/environment`. To learn more about setting environment variables with PAM you should consult the [PAM Sessions] section as well as the documentation on the `pam_env` module here: [http://linux.die.net/man/8/pam_env](http://linux.die.net/man/8/pam_env).

#### Program Supervisors

You may also wish to run R sessions under a program supervisor that modifies their environment or available resources. You can specify a supervisor (and the arguments which control it's behavior) using the `rsession-exec-command` setting. For example:

*/etc/rstudio/rserver.conf*

```ini
rsession-exec-command=nice -n 10
```

This example uses the `nice` command to run all R sessions with a lower scheduling priority. See [http://linux.die.net/man/1/nice](http://linux.die.net/man/1/nice) for more details on `nice`. Note that for `nice` in particular it's possible to accomplish the same thing using the `pam_limits` module (and even specify a custom priority level per user or group). See the [PAM Sessions] and [User Resource Limits] sections for more details.



