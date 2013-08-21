## Other Limits

RStudio Server has a number of other limits not tied to the use of `ulimit` or `cgroups`. These limits are described in this section.

Note that the setting and a few others discussed in the this section are specified in the `/etc/rstudio/rsession.conf` file (rather than the `rserver.conf` file previously referenced).

### File Upload Size

You can limit the maximum size of a file upload by using the `limit-file-upload-size-mb` setting. For example, the following limits file uploads to 100mb:

*/etc/rstudio/rsession.conf*

```ini
limit-file-upload-size-mb=100
```

The default behavior is no limit on the size of file uploads.

### CPU Time per Computation

If you want to prevent runaway computations that consume 100% of the CPU you can set the maximum number of minutes to allow top-level R computations to run for using the `limit-cpu-time-minutes` setting. For example:

*/etc/rstudio/rsession.conf*

```ini
limit-cpu-time-minutes=30
```

This specifies that no top level computation entered at the R console should run for more than 30 minutes. This constraint is implemented by calling the R `setTimeLimit` function immediately prior to handing off console coommands to R. As a result it is possible for a particular script to override this behavior if it knows that it may exeed the threshold. This would be done as follows:

```r
setTimeLimit(cpu = Inf)
# Long running R code here...
```

### XFS Disk Quotas

If your system uses the XFS file system ([http://en.wikipedia.org/wiki/XFS](http://en.wikipedia.org/wiki/XFS)) then RStudio Server can be configured to notify users when they've come close to or exceed their disk quota. You can enable this using the `limit-xfs-disk-quota` setting. For example:

*/etc/rstudio/rsession.conf*

```ini
limit-xfs-disk-quota=1
```

The user's XFS disk quota will be checked when the RStudio IDE loads and a dismissable warning message will be displayed if they are near to or over their quota.




