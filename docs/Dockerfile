FROM ubuntu:bionic

# install quarto manually to a known good version at release
#ARG QUARTO_VERSION=0.9.354

ENV TZ="Etc/UTC"

RUN apt-get update && apt-get install -y --no-install-recommends gnupg wget software-properties-common dirmngr
# set up for installation of R
RUN set -x \
    && export DEBIAN_FRONTEND=noninteractive \
    && apt-key adv --keyserver keyserver.ubuntu.com --recv-keys 0x51716619e084dab9 \
    && apt-get update \
    && apt-get install -y --fix-missing \
    cmake \
    curl \
    jq \
    libcurl4-openssl-dev \
    libssh2-1-dev \
    libssl-dev \
    libxml2-dev \
    locales \
    texlive-full

# install R
RUN wget -qO- https://cloud.r-project.org/bin/linux/ubuntu/marutter_pubkey.asc | tee -a /etc/apt/trusted.gpg.d/cran_ubuntu_key.asc \
    && echo 'deb https://cloud.r-project.org/bin/linux/ubuntu bionic-cran40/' >> /etc/apt/sources.list \
    && apt-get update \
    && apt-get install -y r-base


# install pandoc manually to a known good version
RUN cd /tmp \
    && wget https://github.com/jgm/pandoc/releases/download/2.5/pandoc-2.5-1-amd64.deb \
    && dpkg -i pandoc-2.5-1-amd64.deb

# install devtools and RMarkdown
RUN R -e 'options(download.file.method = "wget"); install.packages("devtools", repos = "https://cran.rstudio.com"); install.packages("rmarkdown", repos = "https://cran.rstudio.com"); install.packages("ggplot2", repos = "https://cran.rstudio.com")'

# temporarily configure to always pull latest Quarto release
# only until we are ready to release 2022.06
ARG QUARTO_VERSION=`curl https://api.github.com/repos/quarto-dev/quarto-cli/releases | jq ".[0].tag_name" | grep -oE '[0-9]+\.[0-9]+\.[0-9]+'`

ENV DEBIAN_FRONTEND=noninteractive
RUN cd /tmp \
   && export QUARTO_VERSION=$(curl https://api.github.com/repos/quarto-dev/quarto-cli/releases | jq ".[0].tag_name" | grep -oE '[0-9]+\.[0-9]+\.[0-9]+') \
	&& wget -q https://github.com/quarto-dev/quarto-cli/releases/download/v$QUARTO_VERSION/quarto-$QUARTO_VERSION-linux-amd64.deb \
	&& dpkg -i quarto-$QUARTO_VERSION-linux-amd64.deb

# Add root directory to path so that Quarto can see it at render time
ENV PATH="${PATH}:/root/bin" 

# set up LANG for building books; otherwise pandoc writes "C" as the language,
# which confuses kindlegen
RUN locale-gen en_US.utf8
ENV LANG=en_US.utf8

# Add Jenkins user
ARG JENKINS_GID=999
ARG JENKINS_UID=999
RUN groupadd -g $JENKINS_GID jenkins && \
    useradd -m -d /var/lib/jenkins -u $JENKINS_UID -g jenkins jenkins && \
    echo "jenkins ALL=(ALL) NOPASSWD: ALL" >> /etc/sudoers

