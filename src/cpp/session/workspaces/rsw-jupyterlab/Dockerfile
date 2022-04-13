
FROM ubuntu:20.04
LABEL maintainer="RStudio IDE Team <ide@rstudio.com>"

RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y \
	awscli \
	make \
	git \
	python3 \
        python3.8-venv \
	python3-pip \
	&& rm -rf /var/lib/apt/lists/*

RUN python3 -m pip install --upgrade setuptools twine wheel build 

