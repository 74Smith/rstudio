ARG OS_ARCH=jammy-x86_64
ARG BRANCH_NAME=mountain-hydrangea
ARG BASE_IMAGE_REGISTRY=263245908434.dkr.ecr.us-east-1.amazonaws.com/jenkins/ide
FROM ${BASE_IMAGE_REGISTRY}:pro-${OS_ARCH}-${BRANCH_NAME}

ARG OS_ARCH
ARG BRANCH_NAME
ARG USERNAME=$USERNAME
ARG UID
ARG USER_UID=$UID
ARG USER_GID=$UID
ARG AWS_ARCH=x86_64
ARG GH_AUTH_PROXY
ARG USER_PROVISIONING_TOKEN
ARG POSTGRES_USER
ARG POSTGRES_PASSWORD
ARG POSTGRES_DB
ARG KUBERNETES_API_URL
ARG USER_CREATION_ENABLED
ARG AUTH_MODE
ARG LMOD_MODULES
ARG PACKAGE_MANAGER_URL
ARG KUBERNETES_NAMESPACE
ARG KUBERNETES_TOKEN
ARG PWB_SESSION_IMAGE
ARG RSTUDIO_NODE_PATH
ARG LOAD_BALANCING_ENABLED
ARG DEFAULT_PYTHON_VERSION="3.13"
ARG PYTHON_VERSIONS="3.13 3.12 3.11 3.10"
ARG R_VERSIONS="4.4 4.3 4.2 4.1 4.0"

# Create the user
RUN groupadd --gid $USER_GID $USERNAME \
    && useradd --uid $USER_UID --gid $USER_GID -m $USERNAME \
    && echo $USERNAME ALL=\(root\) NOPASSWD:ALL > /etc/sudoers.d/$USERNAME \
    && chmod 0440 /etc/sudoers.d/$USERNAME \
    && echo "$USERNAME:$USERNAME" | sudo chpasswd

# If AWS_ARCH is x86_64 and we are on an Ubuntu distribution (check by grepping lsb-release), install gcc-multilib
RUN if [ "$AWS_ARCH" = "x86_64" ] && [ -n "$(grep 'Ubuntu' /etc/lsb-release)" ]; then \
    apt-get update && \
    apt-get install -y gcc-multilib; \
    rm -rf /var/lib/apt/lists/*; \
    fi


# Ensure pam_mkhomedir is available so provisioned users receive home directories at first login when user creation is enabled
RUN if [ "$USER_CREATION_ENABLED" = "1" ]; then \
    apt-get update && \
    apt-get install -y --no-install-recommends libpam-modules && \
    rm -rf /var/lib/apt/lists/* && \
    if ! grep -q "pam_mkhomedir.so" /etc/pam.d/common-session; then \
        printf '\nsession required pam_mkhomedir.so skel=/etc/skel/ umask=0022\n' >> /etc/pam.d/common-session; \
    fi; \
    fi

# Configure NSS module defaults so provisioned users resolve correctly across services when user creation is enabled
COPY src/workbench-nss.conf /tmp/workbench-nss.conf
RUN if [ "$USER_CREATION_ENABLED" = "1" ]; then \
        install -d -m 755 /etc/rstudio && \
        mv /tmp/workbench-nss.conf /etc/rstudio/workbench-nss.conf && \
        chown root:root /etc/rstudio/workbench-nss.conf; \
        chmod 644 /etc/rstudio/workbench-nss.conf; \
    else \
        rm -f /tmp/workbench-nss.conf; \
    fi

# Install AWS CLI v2
RUN curl "https://awscli.amazonaws.com/awscli-exe-linux-${AWS_ARCH}.zip" -o "awscliv2.zip" && \
    unzip awscliv2.zip && \
    ./aws/install && \
    rm -rf awscliv2.zip aws

# Install Docker CLI (static binary) when load balancing is enabled
RUN if [ "$LOAD_BALANCING_ENABLED" = "1" ]; then \
    mkdir -p /opt/docker && \
    DOCKER_VERSION=$(curl -fsSL "https://download.docker.com/linux/static/stable/$(uname -m)/" \
      | grep -oP 'docker-\K[0-9]+\.[0-9]+\.[0-9]+' | sort -V | tail -1) && \
    curl -fsSL "https://download.docker.com/linux/static/stable/$(uname -m)/docker-${DOCKER_VERSION}.tgz" \
    | tar xz --strip-components=1 -C /opt/docker docker/docker; \
    fi

COPY *.lic /var/lib/rstudio-server/
RUN if [[ -e /var/lib/rstudio-server/*.lic ]]; then chmod 600 /var/lib/rstudio-server/*.lic; fi

COPY src/* /pwb/
RUN chown -R ${USERNAME}:${USERNAME} /pwb

RUN chmod +x /pwb/install-r.sh
RUN /pwb/install-r.sh ${R_VERSIONS} >> /tmp/install-r.log 2>&1

RUN chmod +x /pwb/install-python.sh
RUN /pwb/install-python.sh >> /tmp/install-python.log 2>&1

ENV PATH="/opt/python/${DEFAULT_PYTHON_VERSION}/bin:/root/.local/bin:$PATH"

RUN python /pwb/install-pwb.py ${OS_ARCH} ${BRANCH_NAME} > /tmp/pwb.log

# Install dev tools
RUN python3 /pwb/install-dev-tools.py ${OS_ARCH} ${BRANCH_NAME} >> /tmp/dev-tools.log 2>&1

RUN chown -R ${USERNAME}:${USERNAME} /etc/rstudio | :
RUN chown -R ${USERNAME}:${USERNAME} /usr/lib/rstudio-server | :
RUN chown -R ${USERNAME}:${USERNAME} /opt/python | :

RUN touch /usr/share/man/man8/rstudio-server.8
RUN chown ${USERNAME}:${USERNAME} /usr/share/man/man8/rstudio-server.8

COPY src/supervisord.conf /etc/supervisor/supervisord.conf
RUN touch /tmp/supervisor.sock
RUN chmod 777 /tmp/supervisor.sock

RUN chmod +x /pwb/debug.sh
RUN mkdir -p /workspace
COPY .code-workspace* /workspace

# Create user home directory
RUN mkdir -p /home/${USERNAME} && chown ${USER_UID}:${USER_GID} /home/${USERNAME}

# Create build cache
RUN mkdir -p /build_cache && chown ${USER_UID}:${USER_GID} /build_cache

USER ${USERNAME}

ENV CONTAINER_USER=${USERNAME}

# Run the init-dev.sh script
COPY --chown=${USERNAME}:${USERNAME} init-dev.sh /home/${USERNAME}/init-dev.sh
RUN /home/${USERNAME}/init-dev.sh

ENTRYPOINT [ "tini", "--", "python3", "/pwb/run.py" ]
