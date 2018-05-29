# Job Spawner
The Job Spawner provides the capability to launch executables on cluster or containerization software via a REST API, allowing you to easily distribute workloads. For more information on the motivations behind the project and discussion of the Spawner's various desired features, see https://docs.google.com/document/d/1JDCURc7uYgob2OqwVTfldjcd__iQQFoB1Z8r3WZFt0M.

## Running the Spawner

### Building from Source
To build the Job Spawner from source, you must build the root RStudio project using a C++11-compliant compiler. Linux is the only supported platform. We recommend using GCC 4.8+. 

Before attempting to build the source code, make sure all RStudio dependencies are installed by running the following commands:

**Debian systems (Ubuntu 14.04+)**
```
cd <path to rstudio-pro/dependencies/linux>
sudo ./install-dependencies-debian
```

**Yum systems (CentOS6, CentOS7)**
```
cd <path to rstudio-pro/dependencies/linux>
sudo ./install-dependencies-yum
```

From the desired build directory, run the following commands (add -j<parallel factor> to make to parallel build if you have more than one CPU core, ex: `make -j4`):
```
cmake <relative path to rstudio-pro/src/cpp> -DCMAKE_BUILD_TYPE=Debug
make
```
Once the code is built, the spawner can be run from `spawner/rstudio-spawner` in the build directory.

### Installing from binary package
The Job Spawner is shipped with both the RStudio and Monitor packages. Simply install the DEB/RPM RStudio package or unzip the Monitor package to */usr/lib/rstudio-server/bin* and run *rstudio-spawner* as root. 

If installed via the RStudio DEB/RPM package, you can start the spawner as a service with the following command:

```
sudo rstudio-spawner start
```

### Configuration
Before the Job Spawner can be run, it must be properly configured via the config file `/etc/rstudio/spawner.conf`. The following table lists the supported configuration options.

#### Configuration Options

**Server Options** 

There should be one [server] section in the configuration file (see sample config below).

Config Option | Description | Required (Y/N) | Default Value
--- | --- | --- | ---
address | IPv4 or IPv6 address, or path to Unix domain socket | **Y** | 
port | Port number (0-65535) | **Y** (when using IP Address) |
enable-ssl | Toggle usage of SSL encryption for connections | **N** | 0
certificate-file | Certificate chain file of public certificates to present to incoming connections | **Y** | (Only required when SSL is enabled)
certificate-key-file | Certificate private key file used for encryption | **Y** | (Only required when SSL is enabled)
server-user | User to run the executable as. The Spawner should be started as root, and will lower its privilege to this user for normal execution. | **N** | rstudio-server
authorization-enabled | Enables/disables authorization - this is required for all but test systems. Can be 1 (enabled) or 0 (disabled) | **N** | 1
admin-group | Name of the admin group of users that are able to see/control all jobs in the system of other users. | **N** | Empty
thread-pool-size | Size of the thread pools used by the spawner | **N** | Number of CPUs * 2
request-timeout-seconds | Number of seconds a plugin has to process a request before it is considered timed out | **N** | 120
enable-debug-logging | Enables/disables verbose debug logging. Can be 1 (enabled) or 0 (disabled) | **N** | 0
scratch-path | Scratch directory where the spawner and its plugins write temporary state | **N** | /var/lib/rstudio-spawner

**Cluster Options**

There should be one [cluster] section in the configuration file per cluster to connect to / plugin to load (see sample config below).

Config Option | Description | Required (Y/N) | Default Value
--- | --- | --- | ---
name | Friendly name of the cluster | **Y** | 
type | Type of the cluster (for human consumption, display purposes) | **Y** |
exe | Path to the plugin executable for this cluster | **Y** |

#### Sample Configuration

```
[server]
address=127.0.0.1
port=5559
server-user=rstudio-server
admin-group=devops
authorization-enabled=1
thread-pool-size=4
enable-debug-logging=1

[cluster]
name=Local
type=Local
exe=/rstudio-pro/src/cpp-build/spawner/impls/local/rstudio-local-spawner
```

### Launching the Spawner Exectuable
Currently, there is no daemon for the Job Spawner, so it must be run from the command line manually. To do so, locate the `rstudio-spawner` executable under the `spawner` subdirectory in your build output and invoke the following command:

```
sudo ./rstudio-spawner
```

It is recommended the Spawner be run as root (and is required for running the local spawner plugin). This is necessary to spawn processes as other users on the system. The executable immediately drops privilege to run as the server user specified in the configuration file, and never runs as root during normal execution. This is similar to rserver's permission model.


## Using the Spawner

### RSA Crypto

The Job Spawner is intended to be a closed system, meaning that it may only be used by other RStudio services, not directly by the customer. As such, it requires a signature on every request based on an RSA asymmetric key pair. For a sample implementation for creating the signature, see [here](https://github.com/rstudio/rstudio-pro/blob/feature/job-spawner/src/cpp/server_core/sessions/SessionSignature.cpp).

You must create the RSA signature by signing the following fields:

`{HTTP date of request}\n{Request body}`

The signature must be created with the Job Spawner private key, which can be found [here](https://github.com/rstudio/rstudio-pro/blob/feature/job-spawner/src/cpp/spawner/include/spawner/SpawnerKey.hpp)

For example, if your request was sent at 10:43 a.m. on June 29, 2018 and your request body was `Hello world`, you would sign `Wed, 29 Jun 2018 10:43:00 GMT\nHello world`.

Once the message signature is calculated, it must be stamped in the HTTP header `X-RS-Message-Signature` on the request. Failure to do so will result in a `401 Unathorized` response.

### REST API

All interaction with the Job Spawner is done through its REST API, available at `http://[address]:[port]/v1/`, where address and port are specified in the spawner configuration file. 

The REST API is very detailed and too lengthy to cover here. It is documented using Swagger / OpenAPI, and can be found under the source at `swagger/swagger.yaml`. Copy/paste the contents of the swagger file into https://editor.swagger.io to see a human-friendly representation of the file where you can easily see the various endpoints available and what they return.

As mentioned in the previous section, all requests must include the message signature to identitify your application as a trusted Job Spawner application. This is cumbersome and impossible to do when testing the Spawner via the browser or simple applications like Postman. For this reason, the `spawner-proxy` utility can be used to proxy all requests from your browser to the Job Spawner, and sign the requests in the middle. The code can be found [here](https://github.com/rstudio/rstudio-pro/blob/feature/job-spawner/src/cpp/spawner/utils/SpawnerProxyMain.cpp). Note that this binary is not shipped with RStudio as it is only intended for development, so you will have to build RStudio from source to get it. Once the `spawner-proxy` executable is built, simply launch it with no arguments, and it will read your Job Spawner configuration file and initialize appropriately. Then, you can simply route Spawner HTTP requests to it and it will perform all the signature magic for you. **ONLY USE THIS BINARY WHILE TESTING, AND DO NOT SHIP IT TO CUSTOMERS**.

#### Authentication / Authorization

Both authentication and authorization are handled by the use of the RStudio `user-id` Cookie header, which is used by RStudio to authorize users. When authorization is enabled in the spawner, all requests must contain a Cookie header that looks like the following:

```
Cookie: user-id=kfeinauer|Fri%2C%2007%20Dec%202018%2018%3A32%3A48%20GMT|PZDDrzT%2BZXoI5Yg%2BUihEsLeZOiDb%2B22eN2Sk4yncAwk%3D;
```
The cookie contains the requesting user, an expiration date, and an HMAC signature using the `secure-cookie-key` secret key that proves the token was generated by one of RStudio's secured services that has access to said key.

The key is located at either `/etc/rstudio/secure-cookie-key` or `/var/lib/rstudio-server/secure-cookie-key`, preference in that order. If no key exists, it is created at `/var/lib/rstudio-server/secure-cookie-key` by default by the spawner.

This key is protected and only accessible by the root user. It is assumed that it will be kept secret from users, and is thus safe enough to use for authorization purposes. 

To generate the cookie, use the following forumlas:
```
expiration = HTTP date format of desired expiration (ex: Fri, 07 Dec 2018 18:32:48 GMT)
signature = base64( hmac_sha256( <user-id><expiration>, secure-cookie-key ) )`
cookie value = url_encode( <user-id> )|url_encode( <expiration> )|url_encode( signature )
```

To generate cookies, you can also run the *mkcookie* utility located under the *utils* directory.

If testing with the browser, you can use an extension, such as *Modify Headers* and add the cookie to the headers your browser will send. This will let you change your username fairly easy by generating cookies using the *mkcookie* utility and modifying the headers to contain the desired user's credentials.

#### Streaming Endpoints

A few of the API endpoints, such as **/jobs/{jobId}/ouput** or **/jobs/status** are streaming endpoins that only return data is it is generated. The data is delivered using HTTP chunked transfer encoding. You can read more about chunked transfer encoding at https://en.wikipedia.org/wiki/Chunked_transfer_encoding.

#### Plugin Specific Job Configuration

Each plugin can expose its own configuration overrides for submitting jobs that pertain to just that cluster type. For example, the local spawner allows you to specify a PAM profile to execute when the job is started. 

In order to determine which configuration options are available for each plugin, hit the *v1/info* endpoint. 

For example, to specify a PAM profile to run when submitted jobs to the local spawner, you'd add the following json to the job object:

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

For more information on using specific configuration for a plugin, see the README associated with that plugin.
