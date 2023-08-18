FROM ubuntu:bionic

ENV TZ="Etc/UTC"

# Workaround for 'gpg: keyserver receive failed: Cannot assign requested address' error with apt-key adv and ipv6
RUN mkdir ~/.gnupg
RUN echo "disable-ipv6" >> ~/.gnupg/dirmngr.conf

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
    git-core \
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

ADD install-quarto /install-quarto
# temporarily configure to cachebust Docker image layer using latest Quarto release
# _prerelease.json = latest
# _download.json = latest stable
ADD https://quarto.org/docs/download/_prerelease.json quarto_releases
RUN /install-quarto
ENV DEBIAN_FRONTEND=noninteractive

# Add root directory to path so that Quarto can see it at render time
ENV PATH="${PATH}:/root/bin" 

# set up LANG for building books; otherwise pandoc writes "C" as the language,
# which confuses kindlegen
RUN locale-gen en_US.utf8
ENV LANG=en_US.utf8

# set github login from build argument if defined
ARG GITHUB_LOGIN
ENV RSTUDIO_GITHUB_LOGIN=$GITHUB_LOGIN

# Add Jenkins user
ARG JENKINS_GID=999
ARG JENKINS_UID=999
RUN groupadd -g $JENKINS_GID jenkins && \
    useradd -m -d /var/lib/jenkins -u $JENKINS_UID -g jenkins jenkins && \
    echo "jenkins ALL=(ALL) NOPASSWD: ALL" >> /etc/sudoers

