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

### Shared Libraries

You can add elements to the default `LD_LIBRARY_PATH` for R sessions (as determined by the R `ldpaths` script) by adding an `rsession-ld-library-path` entry to the server config file. This might be useful for ensuring that packages can locate external library dependencies that aren't installed in the system standard library paths. For example:

*/etc/rstudio/rserver.conf*

```ini
rsession-ld-library-path=/opt/someapp/lib:/opt/anotherapp/lib
```

Note that this change will not take effect until the server is restarted.

