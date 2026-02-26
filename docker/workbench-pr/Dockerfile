FROM rstudio/rstudio-workbench-preview:jammy-daily

# Install tini for proper init system
RUN apt-get update && \
    apt-get install -y tini && \
    rm -rf /var/lib/apt/lists/*

COPY supervisord.conf /etc/supervisor/supervisord.conf
COPY entrypoint.sh /usr/local/bin/entrypoint.sh
RUN chmod +x /usr/local/bin/entrypoint.sh

COPY *.deb /install/

RUN dpkg -i /install/rstudio-workbench-*.deb && \
    rm -f /install/rstudio-workbench-*.deb

ENTRYPOINT ["tini", "--", "/usr/local/bin/entrypoint.sh"]
