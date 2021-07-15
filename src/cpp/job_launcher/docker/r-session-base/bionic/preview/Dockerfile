FROM ubuntu:bionic

LABEL maintainer="karl@rstudio.com"

EXPOSE 8788/tcp

# Install required packages
RUN apt-get update -y && apt-get install -y \
   wget \
   gdebi \
   rrdtool \
   libuser \
   libuser1-dev \
   libssl1.0.0 \
   libssl-dev \
   libcurl4-gnutls-dev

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
