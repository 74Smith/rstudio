## IP Access Rules

RStudio Server can be configured to deny access to specific IP addresses or ranges of addresses.  Access rules are defined in the configuration file `/etc/rstudio/ip-rules` 

Access rules are established using the `deny` and `allow` directives and are processed in order, with the first matching rule governing whether a given address is allowed or denied. Here is an example:

*/etc/rstudio/ip-rules/*

```ini
deny    192.168.1.1
allow   192.168.1.0/24
allow   10.1.1.0/16
deny    all
```

In this example access is granted to networks 10.1.1.0/16 and 192.168.1.0/24 with the exception of address 192.168.1.1, which is denied access together with all other addresses as defined by the `deny all` rule that is matched last. 

Note that changes to the configuration will not take effect until the server is restarted. 



