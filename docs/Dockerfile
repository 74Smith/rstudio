FROM ubuntu:jammy

ENV TZ="Etc/UTC"

RUN apt-get update && apt-get install -y --no-install-recommends gnupg wget software-properties-common dirmngr && rm -rf /var/lib/apt/lists/*
# set up for installation of R
RUN set -x \
    && export DEBIAN_FRONTEND=noninteractive \
    && apt-get update \
    && apt-get install -y --fix-missing \
    cmake \
    curl \
    jq \
    jupyter \
    git-core \
    libcurl4-openssl-dev \
    libssh2-1-dev \
    libssl-dev \
    libxml2-dev \
    locales \
    python3-yaml \
    && rm -rf /var/lib/apt/lists/*

# install R
RUN wget -qO- https://cloud.r-project.org/bin/linux/ubuntu/marutter_pubkey.asc | tee -a /etc/apt/trusted.gpg.d/cran_ubuntu_key.asc \
    && echo 'deb https://cloud.r-project.org/bin/linux/ubuntu jammy-cran40/' >> /etc/apt/sources.list \
    && apt-get update \
    && apt-get install -y r-base \
    && rm -rf /var/lib/apt/lists/*

# install pandoc manually to a known good version
RUN cd /tmp \
    && wget https://github.com/jgm/pandoc/releases/download/3.1.8/pandoc-3.1.8-1-amd64.deb \
    && dpkg -i pandoc-3.1.8-1-amd64.deb \
    && rm pandoc-3.1.8-1-amd64.deb

# install devtools and RMarkdown
RUN R -e 'options(download.file.method = "wget"); install.packages("devtools", repos = "https://cran.rstudio.com"); install.packages("rmarkdown", repos = "https://cran.rstudio.com"); install.packages("ggplot2", repos = "https://cran.rstudio.com")'

ARG QUARTO_VERSION=1.4.551
RUN cd /tmp \
        && wget -q https://github.com/quarto-dev/quarto-cli/releases/download/v$QUARTO_VERSION/quarto-$QUARTO_VERSION-linux-amd64.deb \
        && dpkg -i quarto-$QUARTO_VERSION-linux-amd64.deb \
        && rm quarto-$QUARTO_VERSION-linux-amd64.deb

# chromium is needed for quarto diagram support, such as 'mermaid' diagrams
# see https://quarto.org/docs/authoring/diagrams.html#chrome-install
RUN quarto install chromium && quarto install tinytex
# additional chromium dependencies needed for quarto's use of puppeteer for diagrams
# see https://github.com/puppeteer/puppeteer/blob/main/docs/troubleshooting.md#running-puppeteer-in-docker
RUN apt-get update \
    && wget -q -O - https://dl-ssl.google.com/linux/linux_signing_key.pub | apt-key add - \
    && sh -c 'echo "deb [arch=amd64] http://dl.google.com/linux/chrome/deb/ stable main" >> /etc/apt/sources.list.d/google.list' \
    && apt-get update \
    && apt-get install -y google-chrome-stable fonts-ipafont-gothic fonts-wqy-zenhei fonts-thai-tlwg fonts-kacst fonts-freefont-ttf libxss1 \
      --no-install-recommends \
    && rm -rf /var/lib/apt/lists/*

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

