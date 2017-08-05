FROM ubuntu:precise

ARG AWS_REGION=us-east-1

# replace httpredir apt source with cloudfront
RUN set -x \
    && sed -i "s/archive.ubuntu.com/$AWS_REGION.ec2.archive.ubuntu.com/" /etc/apt/sources.list 

# install packages 
RUN apt-get update && \
    apt-get install -y \
    bzip2 \
    cmake \
    g++ \
    make \
    libpam-dev \
    libssl-dev \
    sudo \
    uuid-dev \
    wget \
    zlib1g-dev

## run install-boost twice - boost exits 1 even though it has installed good enough for our uses.
## https://github.com/rstudio/rstudio/blob/master/vagrant/provision-primary-user.sh#L12-L15
COPY dependencies/common/install-boost /tmp/
RUN bash /tmp/install-boost || bash /tmp/install-boost

