FROM ubuntu:precise

# set up for installation of R 
RUN set -x \
    && export DEBIAN_FRONTEND=noninteractive \
    && apt-key adv --keyserver keyserver.ubuntu.com --recv-keys E084DAB9 \
    && echo 'deb http://cran.rstudio.com/bin/linux/ubuntu precise/' >> /etc/apt/sources.list \
    && apt-get update

# install R itself
RUN apt-get install -y r-base 

# install other packages needed
RUN apt-get install -y \
    cmake \
    libcurl4-openssl-dev \
    libssh2-1-dev \
    libssl-dev \
    texlive-fonts-recommended \
    texlive-latex-base \
    texlive-latex-extra \
    texlive-latex-recommended \
    wget

# install pandoc manually; the pandoc version in precise (1.9) is too old to
# work with rmarkdown 
RUN cd /tmp \
    && wget https://github.com/jgm/pandoc/releases/download/1.19.2.1/pandoc-1.19.2.1-1-amd64.deb \
    && dpkg -i pandoc-1.19.2.1-1-amd64.deb

# install devtools and bookdown
RUN R -e 'options(download.file.method = "wget"); install.packages("devtools", repos = "https://cran.rstudio.com"); devtools::install_github("rstudio/bookdown", ref = "b318ddd096e468b8ff0962fbb87c4037b0019309")'

# set up LANG for building books; otherwise pandoc writes "C" as the language,
# which confuses kindlegen
RUN locale-gen en_US.utf8
ENV LANG=en_US.utf8

