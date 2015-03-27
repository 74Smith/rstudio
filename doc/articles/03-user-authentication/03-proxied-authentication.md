## Proxied Authentication

You can configure RStudio Server to participate in an existing web-based single-sign-on authentication scheme using proxied authentication. In this configuration all traffic to RStudio Server is handled by a proxy server which also handles user authentication. 

In this configuration the proxy server adds a special HTTP header to requests to RStudio Server letting it know which authenticated user is making the request. RStudio Server trusts this header, launching and directing traffic to an R session owned by the specified user.

### Enabling Proxied Authentication

To enable proxied authentication you need to specify both the `auth-proxy` and `auth-proxy-sign-in-url` settings (the sign-in URL is the  absolute URL to the page that users should be redirected to for sign-in). For example:

*/etc/rstudio/rserver.conf*

```ini
auth-proxy=1
auth-proxy-sign-in-url=http://example.com/sign-in
```

Note that changes to the configuration will not take effect until the server is restarted.

### Implementing the Proxy

When proxying pre-authenticated traffic to RStudio Server you need to include a special HTTP header (`X-RStudio-Username`) with each request indicating which user the request is associated with. For example:

```ini
X-RStudio-Username: jsmith
```

It's also possible to specify both a system username and a display username (in the case where system accounts are dynamically provisioned and don't convey actual user identity). For example:

```ini
X-RStudio-Username: rsuser24/jsmith
```

When implementing the proxy it's important to remember that RStudio Server will always trust the `X-RStudio-Username` header to authenticate users. It's therefore critical from the standpoint of security that all requests originating from the proxy have this header set explicitly by the proxy (as opposed to the header being set by a remote client).

#### Customizing the Header Name

You can customize the name of the HTTP header used to determine the user's identity via the `auth-proxy-user-header` setting. For example, to use the header `X-Proxied-Username` rather than the default `X-RStudio-Username` you would use:

*/etc/rstudio/rserver.conf*

```ini
auth-proxy-user-header=X-Proxied-Username
```












