#!/bin/bash

# Install required packages to install more software 
TO_INSTALL=("python3" "python3-pip")
echo "Installing ${TO_INSTALL[@]}..."
apt-get update && \
apt-get install -y ${TO_INSTALL[@]}
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "An error occurred while installing packages (${TO_INSTALL[@]}): ${STATUS}"
    exit $STATUS
fi
echo "Done."

pip3 install --upgrade pip

hash -d pip3

pip3 install \
    jupyter \
    jupyterlab \
    rsp_jupyter \
    rsconnect_jupyter

# Install `rsconnect-jupyter` as a jupyter extension
jupyter-nbextension install --sys-prefix --py rsp_jupyter

# Enable JavaScript extension
jupyter-nbextension enable --sys-prefix --py rsp_jupyter

# Install `rsconnect-jupyter` as a jupyter extension
jupyter-nbextension install --sys-prefix --py rsconnect_jupyter

# Enable JavaScript extension
jupyter-nbextension enable --sys-prefix --py rsconnect_jupyter

# Enable Python extension
jupyter-serverextension enable --sys-prefix --py rsconnect_jupyter