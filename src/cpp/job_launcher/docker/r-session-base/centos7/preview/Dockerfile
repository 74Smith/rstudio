FROM centos:7

LABEL maintainer="karl@rstudio.com"

EXPOSE 8788/tcp

# update repos
RUN set -x \
    && yum install epel-release -y

RUN yum install -y \
    wget \
    rrdtool \
    libuser-devel \
    openssl-devel \
    libcurl-devel

# install RStudio Server Pro session bits
ARG RSTUDIO_DOWNLOAD_URL=https://www.rstudio.org/download/latest/preview
RUN wget \
    ${RSTUDIO_DOWNLOAD_URL}/session/redhat6_64/rsp-session-centos6-latest.tar.gz
RUN mkdir -p /usr/lib/rstudio-server
RUN tar -zxvf ./rsp-session-centos6-latest.tar.gz -C /usr/lib/rstudio-server/
RUN mv /usr/lib/rstudio-server/rsp-session*/* /usr/lib/rstudio-server/
RUN rm -rf /usr/lib/rstudio-server/rsp-session*

# clean up zip
RUN rm -f ./rsp-session-centos6-latest.tar.gz
