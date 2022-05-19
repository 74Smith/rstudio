# Pulled from https://github.com/jupyterlab/extension-examples

# Copyright (c) 2020, Project Jupyter Contributors.
# All rights reserved.

# Use base jupyter image that comes with jupyterlab
FROM jupyter/base-notebook

USER root

RUN set -x \
    && apt-get clean -y && apt-get update -y \
    && apt-get install -y \
    curl

# Upgrade JupyterLab
RUN python -m pip install --upgrade jupyterlab

# Install R and Shiny
ARG R_VERSION=4.1.0
ARG PLATFORM=ubuntu-2004
ARG R_SCRIPT_LOCATION="/opt/R/${R_VERSION}/bin/Rscript"
RUN curl -o /tmp/r-${R_VERSION}_1_amd64.deb -O "https://cdn.rstudio.com/r/${PLATFORM}/pkgs/r-${R_VERSION}_1_amd64.deb" && sudo apt-get install -y "/tmp/r-${R_VERSION}_1_amd64.deb"
RUN ${R_SCRIPT_LOCATION} -e "install.packages('shiny', repos='https://cran.rstudio.com/')"

USER 1000
