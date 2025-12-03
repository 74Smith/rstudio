FROM rstudio/rstudio-workbench-preview:jammy-daily

COPY *.deb /install/

RUN dpkg -i /install/rstudio-workbench-*.deb && \
    rm -f /install/rstudio-workbench-*.deb
