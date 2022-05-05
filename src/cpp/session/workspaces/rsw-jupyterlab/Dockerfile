FROM ubuntu:20.04
LABEL maintainer="RStudio IDE Team <ide@rstudio.com>"

ARG DEBIAN_FRONTEND=noninteractive
RUN set -x \
    && apt-get clean -y && apt-get update -y \ 
    && apt-get install -y \
    awscli \
    curl \
    build-essential \ 
    git \
    sudo 

# Install R and Shiny for automated tests
ARG R_VERSION=4.1.0
ARG PLATFORM=ubuntu-2004
ARG R_SCRIPT_LOCATION="/opt/R/${R_VERSION}/bin/Rscript"
RUN curl -o /tmp/r-${R_VERSION}_1_amd64.deb -O "https://cdn.rstudio.com/r/${PLATFORM}/pkgs/r-${R_VERSION}_1_amd64.deb" && sudo apt-get install -y "/tmp/r-${R_VERSION}_1_amd64.deb"
RUN ${R_SCRIPT_LOCATION} -e "install.packages('shiny', repos='https://cran.rstudio.com/')"
RUN ln -s /opt/R/${R_VERSION}/bin/R /usr/local/bin/R \
    && ln -s /opt/R/${R_VERSION}/bin/Rscript /usr/local/bin/Rscript

# Install Quarto for automated tests
ARG QUARTO_VERSION=0.9.355
RUN curl -fsSL -o /tmp/quarto-${QUARTO_VERSION}-linux-amd64.deb -O "https://github.com/quarto-dev/quarto-cli/releases/download/v0.9.355/quarto-0.9.355-linux-amd64.deb" \
    && sudo apt-get install -y "/tmp/quarto-${QUARTO_VERSION}-linux-amd64.deb"
# Install python 3.7
ARG PYTHON_VERSION="3.7.7"
RUN mkdir /opt/python && curl -fsSL -o /opt/python/miniconda.sh https://repo.anaconda.com/miniconda/Miniconda3-latest-Linux-x86_64.sh && chmod 755 /opt/python/miniconda.sh
RUN /opt/python/miniconda.sh -b -p /opt/python/miniconda
RUN /opt/python/miniconda/bin/conda create --quiet --yes \
    --prefix /opt/python/"${PYTHON_VERSION}" \
    --channel conda-forge \
    python="${PYTHON_VERSION}"  "pip<20.1"
RUN /opt/python/"${PYTHON_VERSION}"/bin/pip install --upgrade pip setuptools twine wheel build jupyter-packaging jupyter jupyterlab
ENV PATH="/opt/python/${PYTHON_VERSION}/bin:$PATH"

# Install recent version of nodejs
RUN curl -sL https://deb.nodesource.com/setup_16.x | bash -
RUN apt-get install -y nodejs

# Building with Jupyter tools requires this specific version
RUN npm install -g typescript@4.1.3 playwright
RUN npx playwright install && npx playwright install-deps

ARG JENKINS_GID=999
ARG JENKINS_UID=999
COPY jenkins/*id.sh /tmp/
RUN /tmp/clean-uid.sh $JENKINS_UID && \
    /tmp/clean-gid.sh $JENKINS_GID

RUN groupadd -g $JENKINS_GID jenkins && \
    useradd -m -d /var/lib/jenkins -u $JENKINS_UID -g jenkins jenkins && \
    echo "jenkins ALL=(ALL) NOPASSWD: ALL" >> /etc/sudoers
