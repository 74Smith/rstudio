FROM ubuntu:noble

ARG BRANCH_NAME="latest"

RUN apt-get update -qq \
 && DEBIAN_FRONTEND=noninteractive apt-get install --no-install-recommends -y \
      curl \
      jq \
      ca-certificates

COPY src/create-components.sh /tmp/create-components.sh
RUN chmod +x /tmp/create-components.sh
RUN /tmp/create-components.sh
RUN rm -rf /tmp/create-components.sh

COPY rstudio-server* /usr/lib/rstudio-server/

COPY src/run.sh /run.sh

ENTRYPOINT ["/run.sh"]
