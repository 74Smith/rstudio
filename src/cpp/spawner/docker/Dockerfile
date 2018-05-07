from ubuntu:16.04

RUN echo "deb http://cran.rstudio.com/bin/linux/ubuntu xenial/" \
        | tee -a /etc/apt/sources.list

RUN gpg --keyserver keyserver.ubuntu.com --recv-key E084DAB9
RUN gpg -a --export E084DAB9 | apt-key add -

RUN apt-get update &&  \
    apt-get install -y \
    openssl            \
    r-base             \
    r-base-dev         \
    vim                \
    gdbserver

# create user
ARG GID=999
ARG UID=999
RUN groupadd -g $GID kfeinauer && \
    useradd -m -d /var/lib/kfeinauer -u $UID -g kfeinauer kfeinauer && \
    echo "kfeinauer ALL=(ALL) NOPASSWD: ALL" >> /etc/sudoers

