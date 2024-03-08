ARG PLATFORM=linux/amd64
FROM --platform=${PLATFORM} ubuntu:22.04

# Install dependencies
RUN apt-get update && apt-get install -y \
    libuser1-dev

RUN touch /etc/libuser.conf