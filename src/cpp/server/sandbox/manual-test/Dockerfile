FROM ubuntu:bionic

RUN export DEBIAN_FRONTEND=noninteractive \
    && apt-get update \
    && apt-get install -y \
        python3 \
    && rm -rf /var/lib/apt/lists/*

RUN useradd -m -c "Alice User" alice
RUN useradd -m -c "Bob User" bob

RUN mkdir \
    /data \
    /data/source \
    /data/target \
    /data/empty

RUN touch /data/source/source.txt /data/target/target.txt

COPY *.json *.py /data/

ARG BUNDLE=rsp-monitor-connect-amd64-2021-07.0.200.tar.gz
COPY ${BUNDLE} /bundle.tar.gz
RUN mkdir /rsp-monitor \
    && cd /rsp-monitor \
    && tar zxf /bundle.tar.gz --strip-components=1 \
    && rm -f /bundle.tar.gz

