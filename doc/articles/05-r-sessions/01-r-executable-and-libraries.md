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

### Locating Shared Libraries

You can add elements to the default `LD_LIBRARY_PATH` for R sessions (as determined by the R `ldpaths` script) by adding an `rsession-ld-library-path` entry to the server config file. This might be useful for ensuring that packages can locate external library dependencies that aren't installed in the system standard library paths. For example:

*/etc/rstudio/rserver.conf*

```ini
rsession-ld-library-path=/opt/someapp/lib:/opt/anotherapp/lib
```

Note that this change will not take effect until the server is restarted.

### Customzing Session Launches

You may want to set other environment variables and/or do other customizations of the way RStudio Server launches R sessions. Some example uses of this might be:

- To set additional environment variables (e.g. `OMP_NUM_THREADS`)
- To run R sessions via the `nice` utility to create a custom CPU priority

To do this you can use the `rsession-path` option to specify a wrapper script for the launching of sessions. For example:

*/etc/rstudio/rserver.conf*

```ini
rsession-path=/usr/lib/rstudio-server/bin/rsession-custom
```

In this example `rsession-custom` is a shell script that wraps the launching of the underlying `rsession` executable. It might look something like this:

```bash
#!/bin/bash

export OMP_NUM_THREADS=4 

/usr/lib/rstudio-server/bin/rsession "$@"
```

Note that on Debian/Ubuntu systems the RStudio AppArmor profile restricts the execution of binaries by the RStudio Server process to executables with paths conforming to selected patterns. If you want your custom RStudio session launch script to be callable it needs to meet two criteria:

1) It should be located in the `/usr/lib/rstudio-server/bin` directory
2) It should start with `rsession` (e.g. `resssion-custom`, `rsession-launch`, etc.)

You should also be sure to include the `$@"` in the command that invokes `rsession` (that directive forwards all command line arguments). 





