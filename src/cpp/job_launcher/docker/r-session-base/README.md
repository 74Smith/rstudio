rstudio/r-session-base
======================

This docker image contains the `rsession` binary and all other necessary binaries needed to run `rsession` within a docker container. This is intended to be used with the RStudio Job Launcher for launching sessions on container orchestration platforms such as Kubernetes.

Examples:

```
docker pull rstudio/r-session-base:latest
docker pull rstudio/r-session-base:preview
docker pull rstudio/r-session-base:1.2
```

# Base Image

This docker image is intended to be used as a base image, not directly. The `rsession` executable requires at least one version of R on the container. Use this image as a base image for your container images, and install any versions of R you want within the Dockerfile. For example:

```bash
FROM rstudio/r-session-base:latest

# install R
RUN yum install -r R

# install R packages
...
```

For a more complete image that contains everything you need to run a launcher session directly without any additional setup, see the [r-session-complete](https://hub.docker.com/r/rstudio/r-session-complete) images.
