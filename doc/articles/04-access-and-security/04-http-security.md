
## HTTP Security

### Frame Ancestors

By default RStudio Server does not allow itself to be embedded as an iframe within another web page. This is to prevent a UI redress attack (e.g. clickjacking, see <https://en.wikipedia.org/wiki/Clickjacking> for details). You can control this behavior using the `www-frame-ancestors` option. For example, to allow embedding of the RStudio IDE in an iframe served from *the same domain* you would use:

*/etc/rstudio/rserver.conf*

```ini
www-frame-ancestors=self
```

To enable embedding of the RStudio IDE from any domain you would use:

*/etc/rstudio/rserver.conf*

```ini
www-frame-ancestors=all
```

To prevent iframe embedding entirely you can either omit this setting (as it is the default behavior) or specify `www-frame-ancestors=none`.

#### HTTP Headers

This option is implemented by setting two HTTP headers (one supported by newer browsers and one deprecated header supported by nearly all browsers). These headers are `Content-Security-Policy` and `X-Frame-Options`. For example, when you specify the `self` option the following HTTP headers are set:

```ini
Content-Security-Policy: frame-ancestors 'self'
X-Frame-Options: SAMEORIGIN
```


