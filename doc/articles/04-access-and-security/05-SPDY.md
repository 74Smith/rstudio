---
output: pdf_document
---
## SPDY

### Overview

RStudio Server Pro provides experimental support for the [SPDY](http://en.wikipedia.org/wiki/SPDY) network protocol ([draft 3.1](http://www.chromium.org/spdy/spdy-protocol/spdy-protocol-draft3-1) of the protocol is implemented). The implementation uses the SPDY module provided by [nginx 1.8](http://nginx.org/en/docs/http/ngx_http_spdy_module.html).

Note that SPDY is not supported on RedHat/CentOS 5 or SUSE 11, however is supported on RedHat/CentOS 6 and 7 as well as Ubuntu and Debian systems.

### Configuration

Using SPDY requires that you also use SSL. See the section on [Secure Sockets (SSL)] for additional information on configuring SSL.

You can enable SPDY via the `spdy-enabled` setting along with related settings that configure various aspects of SPDY behavior. For example:

*/etc/rstudio/rserver.conf*

```ini
ssl-enabled=1
ssl-certificate=/var/certs/your_domain_name.crt
ssl-certificate-key=/var/certs/your_domain_name.key
spdy-enabled=1
spdy-headers-comp=0
spdy-chunk-size-kb=8
```

The `spdy-headers-comp` parameter sets the header compression level of a response in a range from 1 (fastest, less compression) to 9 (slowest, best compression). The special value 0 turns off the header compression. The default is 0 (disabled).

The `spdy-chunk-size-kb` parameter sets the maximum size of chunks into which the response body is [sliced](http://www.chromium.org/spdy/spdy-protocol/spdy-protocol-draft2#TOC-Data-frames). A too low value results in higher overhead. A too high value impairs prioritization due to [HOL blocking](http://en.wikipedia.org/wiki/Head-of-line_blocking). The default is 8k.







