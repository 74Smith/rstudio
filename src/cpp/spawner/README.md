# Job Spawner
The Job Spawner provides the capability to launch executables on cluster or containerization software via a REST API, allowing you to easily distribute workloads. For more information on the motiviations behind the project and discussion of the Spawner's various desired features, see https://docs.google.com/document/d/1JDCURc7uYgob2OqwVTfldjcd__iQQFoB1Z8r3WZFt0M.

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
Coming soon! For now, please build from source.

### Configuration
Before the Job Spawner can be run, it must be properly configured via the config file `/etc/rstudio/spawner.conf`. The following table lists the supported configuration options.

**Server Options** 

Config option | Value type 
--- | --- 
address | IPv4 or IPv6 address, or path to unix domain socket
port | Port number (0-65535)
server-user | User to run the exectuable as. The Spawner should be started as root, and will lower its privilege to this user for normal execution.
admin-users | Comma-separated list of users that are able to see/control all jobs in the system of other users.
