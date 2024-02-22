FROM ubuntu:jammy-20240125
LABEL maintainer="Posit IDE Team <ide@posit.co>"

ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && \
    apt-get install -y \
    awscli \
    curl \
    build-essential \ 
    git \
    sudo \
    gdebi-core 

# install modern version of nodejs
RUN curl -fsSL https://deb.nodesource.com/setup_20.x | sudo -E bash - && \
    apt-get install -y nodejs



ARG PYTHON_VERSION=3.12.1
RUN sudo curl -O https://cdn.rstudio.com/python/ubuntu-2204/pkgs/python-${PYTHON_VERSION}_1_amd64.deb
RUN sudo gdebi -n python-${PYTHON_VERSION}_1_amd64.deb
RUN /opt/python/${PYTHON_VERSION}/bin/pip install --upgrade pip twine build jupyter jupyterlab 
ENV PATH="/opt/python/${PYTHON_VERSION}/bin:$PATH"

ARG JENKINS_GID=999
ARG JENKINS_UID=999
COPY jenkins/*id.sh /tmp/
RUN /tmp/clean-uid.sh $JENKINS_UID && \
    /tmp/clean-gid.sh $JENKINS_GID

RUN groupadd -g $JENKINS_GID jenkins && \
    useradd -m -d /var/lib/jenkins -u $JENKINS_UID -g jenkins jenkins && \
    echo "jenkins ALL=(ALL) NOPASSWD: ALL" >> /etc/sudoers

