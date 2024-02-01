ARG OS_ARCH=jammy-x86_64
ARG BRANCH_NAME=mountain-hydrangea
ARG IMAGE_PREFIX
FROM 263245908434.dkr.ecr.us-east-1.amazonaws.com/jenkins/ide:${IMAGE_PREFIX}${OS_ARCH}-${BRANCH_NAME}

ARG OS_ARCH
ARG BRANCH_NAME
ARG USERNAME=$USERNAME
ARG UID
ARG USER_UID=$UID
ARG USER_GID=$UID
ARG AWS_ARCH=x86_64
ARG IS_PRO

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
RUN chmod 600 /var/lib/rstudio-server/*.lic

# Install pip
COPY src/install-pip.sh /tmp/install-pip.sh
RUN chmod +x /tmp/install-pip.sh
RUN /tmp/install-pip.sh && rm /tmp/install-pip.sh

# Install Python packages in virtual environment
RUN python3 -m pip install --upgrade pip
COPY src/requirements.txt /tmp/requirements.txt
RUN pip install -r /tmp/requirements.txt > /tmp/pip.log
COPY src/install-pwb.py /tmp/install-pwb.py
RUN python3 /tmp/install-pwb.py ${OS_ARCH} ${BRANCH_NAME} > /tmp/pwb.log

RUN chown -R ${USERNAME}:${USERNAME} /etc/rstudio | :
RUN chown -R ${USERNAME}:${USERNAME} /usr/lib/rstudio-server | :

RUN touch /usr/share/man/man8/rstudio-server.8
RUN chown ${USERNAME}:${USERNAME} /usr/share/man/man8/rstudio-server.8

COPY src/supervisord.conf /etc/supervisor/supervisord.conf
RUN touch /tmp/supervisor.sock
RUN chmod 777 /tmp/supervisor.sock
COPY src/run.py /

# Create user home directory
RUN mkdir -p /home/${USERNAME} && chown ${USER_UID}:${USER_GID} /home/${USERNAME}

USER ${USERNAME}

# Run the init-dev.sh script
COPY --chown=${USERNAME}:${USERNAME} init-dev.sh /home/${USERNAME}/init-dev.sh
RUN /home/${USERNAME}/init-dev.sh

ENV USER=${USERNAME}
ENV IS_PRO=${IS_PRO}

ENTRYPOINT [ "python3", "/run.py" ]
