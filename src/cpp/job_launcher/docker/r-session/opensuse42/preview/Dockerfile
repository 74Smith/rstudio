FROM opensuse:42.3

LABEL maintainer="karl@rstudio.com"

EXPOSE 8788/tcp

# update repos
RUN set -x \
    && zypper --non-interactive update -y

RUN zypper --non-interactive install -y \
    wget

# install RStudio Server Pro session bits
ARG RSTUDIO_DOWNLOAD_URL=https://www.rstudio.org/download/latest/preview
RUN wget \
    ${RSTUDIO_DOWNLOAD_URL}/server/suse12_64/rstudio-server-suse-pro-latest-x86_64.rpm
RUN zypper --non-interactive --no-gpg-checks install -y ./rstudio-server-suse-pro-latest-x86_64.rpm

# clean up RPM
RUN rm -f ./rstudio-server-rhel-pro-latest-x86_64.rpm

# delete the RSP bits that we don't need
RUN rm -rf \
    /usr/lib/rstudio-server/extras \
    /usr/lib/rstudio-server/www-admin \
    /usr/lib/rstudio-server/www-workspaces \
    /usr/lib/rstudio-server/conf \
    /usr/lib/rstudio-server/bin/locktester \
    /usr/lib/rstudio-server/bin/rserver-admin \
    /usr/lib/rstudio-server/bin/rserver-session-reaper \
    /usr/lib/rstudio-server/bin/rserver-pam \
    /usr/lib/rstudio-server/bin/rserver \
    /usr/lib/rstudio-server/bin/rworkspaces \
    /usr/lib/rstudio-server/bin/rstudio-launcher \
    /usr/lib/rstudio-server/bin/rstudio-*-launcher \
    /usr/lib/rstudio-server/bin/license-manager* \
    /usr/lib/rstudio-server/bin/rserver-http \
    /usr/lib/rstudio-server/bin/rstudio-server \
    /usr/lib/rstudio-server/bin/pamtester \
    /usr/lib/rstudio-server/bin/rpcsend

