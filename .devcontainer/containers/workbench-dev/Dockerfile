ARG OS_ARCH=jammy-x86_64
ARG BRANCH_NAME=mountain-hydrangea
FROM 263245908434.dkr.ecr.us-east-1.amazonaws.com/jenkins/ide:pro-${OS_ARCH}-${BRANCH_NAME}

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
ARG KUBERNETES_NAMESPACE
ARG KUBERNETES_TOKEN
ARG PWB_SESSION_IMAGE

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
    fi

# Install AWS CLI v2
RUN curl "https://awscli.amazonaws.com/awscli-exe-linux-${AWS_ARCH}.zip" -o "awscliv2.zip" && \
    unzip awscliv2.zip && \
    ./aws/install && \
    rm -rf awscliv2.zip aws

COPY *.lic /var/lib/rstudio-server/
RUN if [[ -e /var/lib/rstudio-server/*.lic ]]; then chmod 600 /var/lib/rstudio-server/*.lic; fi

COPY src/* /pwb/
RUN chown -R ${USERNAME}:${USERNAME} /pwb

# Install pip
RUN chmod +x /pwb/install-pip.sh
RUN /pwb/install-pip.sh && rm /pwb/install-pip.sh

# Install Python packages in virtual environment
RUN python3 -m pip install --upgrade pip
RUN pip install -r /pwb/requirements.txt > /tmp/pip.log
RUN python3 /pwb/install-pwb.py ${OS_ARCH} ${BRANCH_NAME} > /tmp/pwb.log

RUN chown -R ${USERNAME}:${USERNAME} /etc/rstudio | :
RUN chown -R ${USERNAME}:${USERNAME} /usr/lib/rstudio-server | :

RUN touch /usr/share/man/man8/rstudio-server.8
RUN chown ${USERNAME}:${USERNAME} /usr/share/man/man8/rstudio-server.8

COPY src/supervisord.conf /etc/supervisor/supervisord.conf
RUN touch /tmp/supervisor.sock
RUN chmod 777 /tmp/supervisor.sock

# Create user home directory
RUN mkdir -p /home/${USERNAME} && chown ${USER_UID}:${USER_GID} /home/${USERNAME}

# Create build cache
RUN mkdir -p /build_cache && chown ${USER_UID}:${USER_GID} /build_cache

USER ${USERNAME}

ENV CONTAINER_USER=${USERNAME}

# Run the init-dev.sh script
COPY --chown=${USERNAME}:${USERNAME} init-dev.sh /home/${USERNAME}/init-dev.sh
RUN /home/${USERNAME}/init-dev.sh

ENTRYPOINT [ "python3", "/pwb/run.py" ]
