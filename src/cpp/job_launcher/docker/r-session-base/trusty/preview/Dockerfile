FROM ubuntu:trusty

LABEL maintainer="karl@rstudio.com"

EXPOSE 8788/tcp

# update system
RUN set -x \
    && apt-get update -y

# install necessary packages
RUN apt-get update -y && apt-get install -y \
    gdebi \
    rrdtool \
    wget \
    libssl-dev \
    libcurl4-gnutls-dev \
    libuser1-dev

# install RStudio Server Pro session bits
ARG RSTUDIO_DOWNLOAD_URL=https://www.rstudio.org/download/latest/preview
RUN wget \
    ${RSTUDIO_DOWNLOAD_URL}/session/ubuntu64/rsp-session-trusty-latest.tar.gz
RUN mkdir -p /usr/lib/rstudio-server
RUN tar -zxvf ./rsp-session-trusty-latest.tar.gz -C /usr/lib/rstudio-server/
RUN mv /usr/lib/rstudio-server/rsp-session*/* /usr/lib/rstudio-server/
RUN rm -rf /usr/lib/rstudio-server/rsp-session*

# clean up zip
RUN rm -f ./rsp-session-trusty-latest.tar.gz
