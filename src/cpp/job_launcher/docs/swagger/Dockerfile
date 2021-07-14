FROM ubuntu:xenial

# update existing packages
RUN apt-get update -y

# install packages needed
RUN apt-get install -y \
    asciidoctor \
    cmake \
    default-jdk \
    g++ \
    git \
    gradle \
    wget  

# create jenkins user, make sudo. try to keep this toward the bottom for less cache busting
ARG JENKINS_GID=999
ARG JENKINS_UID=999
RUN groupadd -g $JENKINS_GID jenkins && \
    useradd -m -d /var/lib/jenkins -u $JENKINS_UID -g jenkins jenkins && \
    echo "jenkins ALL=(ALL) NOPASSWD: ALL" >> /etc/sudoers 
