FROM mcr.microsoft.com/playwright:v1.41.2-jammy
LABEL maintainer="Posit IDE Team <ide@posit.co>"

ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && \
    apt-get install -y \
    awscli \
    curl \
    build-essential \ 
    git \
    sudo \
    gdebi-core \
    r-base

# install modern version of nodejs
RUN curl -fsSL https://deb.nodesource.com/setup_20.x | sudo -E bash - && \
    apt-get install -y nodejs

# install python
ARG PYTHON_VERSION=3.12.1
RUN sudo curl -O https://cdn.rstudio.com/python/ubuntu-2204/pkgs/python-${PYTHON_VERSION}_1_amd64.deb
RUN sudo gdebi -n python-${PYTHON_VERSION}_1_amd64.deb
ENV PATH="/opt/python/${PYTHON_VERSION}/bin:$PATH"
RUN /opt/python/${PYTHON_VERSION}/bin/pip install --upgrade pip twine build jupyter jupyterlab 

# install automated test dependencies
RUN pip install pytest pytest-jupyter numpy matplotlib
ARG QUARTO_VERSION=1.4.550
RUN curl -fsSL -o /tmp/quarto-${QUARTO_VERSION}-linux-amd64.deb -O "https://github.com/quarto-dev/quarto-cli/releases/download/v${QUARTO_VERSION}/quarto-${QUARTO_VERSION}-linux-amd64.deb" \
    && apt-get install -y "/tmp/quarto-${QUARTO_VERSION}-linux-amd64.deb"
RUN Rscript -e "install.packages('shiny', repos='https://cran.rstudio.com/')"

ARG JENKINS_GID=999
ARG JENKINS_UID=999
COPY jenkins/*id.sh /tmp/
RUN /tmp/clean-uid.sh $JENKINS_UID && \
    /tmp/clean-gid.sh $JENKINS_GID

RUN groupadd -g $JENKINS_GID jenkins && \
    useradd -m -d /var/lib/jenkins -u $JENKINS_UID -g jenkins jenkins && \
    echo "jenkins ALL=(ALL) NOPASSWD: ALL" >> /etc/sudoers

