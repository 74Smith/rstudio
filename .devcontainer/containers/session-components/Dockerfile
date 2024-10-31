FROM ubuntu:noble

COPY rstudio-server/ /usr/lib/rstudio-server/

COPY src/run.sh /run.sh

ENTRYPOINT ["/run.sh"]
