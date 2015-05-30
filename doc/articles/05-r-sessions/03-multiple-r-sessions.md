## Multiple R Sessions

RStudio Server Professional enables users to have multiple concurrent R sessions on a single server or load balanced cluster of servers. The open-source version of RStudio Server and previous versions of the Profesional edition support only a single session at a time. 

If you wish disable support for multiple sessions you can use the `server-multi-session` option. For example:

*/etc/rstudio/rserver.conf*

```ini
server-multi-session=0
```


