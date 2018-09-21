#!/bin/bash

# Arguments ========================================================================================
SLURM_V=17.11.9-2
SLURM_MD5=f0d0fbc730a0f7d1fa02081e2c514ee8
MUNGE_V=0.5.13

shopt -s nocasematch
while [[ $1 != "" ]]; do
    kvPair=($(echo $1 | tr "=" " "))
    case ${kvPair[0]} in
        "SLURM_V")
            SLURM_V=${kvPair[1]}
            ;;
        "SLURM_MD5")
            SLURM_MD5=${kvPair[1]}
            ;;
        "MUNGE_V")
            MUNGE_V=${kvPair[1]}
            ;;
        "help")
            echo "Usage: ./install_slurm.sh [OPTIONS]"
            echo "  OPTIONS:"
            echo "      help                Display this menu."
            echo "      slurm_v             The slurm version to use. If this is set, \"slurm_md5\" is required. Default: 17.11.9-2."
            echo "      slurm_md5           The MD5 of the tarball for the specified slurm version. Required if \"slurm_v\" is set." 
            echo "      munge_v             The specified Munge version. Must be compatible with \"slurm_v\". Default: 0.5.13." 
            exit 0
            ;;
        *)
            echo "Warning: Unknown argument (${kvPair[0]}=${kvPair[1]}). Skipping."
            ;;
    esac
    shift
done    
shopt -u nocasematch

# Constants ========================================================================================
SLURM_URL="https://download.schedmd.com/slurm/slurm-${SLURM_V}.tar.bz2"
MUNGE_URL="https://github.com/dun/munge/archive/munge-${MUNGE_V}.tar.gz"

# Install required packages
# To install more software 
TO_INSTALL=("wget" "libssl-dev" "python" "bzip2" "make" "gcc" "gdb")
echo "Installing ${TO_INSTALL[@]}..."
apt-get install -y ${TO_INSTALL[@]}

STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "An error occurred while installing packages (${TO_INSTALL[@]}): ${STATUS}"
    exit $STATUS
fi
echo "Done."

# Create slurm user.
echo "Creating slurm user..."
groupadd -g 1021 slurm
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Unable to create a user group for the slurm user: $STATUS"
    exit $STATUS
fi

useradd -g 1021 -u 1021 -r slurm 
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Unable to create the slurm user: $STATUS"
    exit $STATUS
fi

echo "%vagrant ALL=NOPASSWD:ALL" | tee -a /etc/sudoers.d/vagrant
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Unable to update slurm password rules: $STATUS"
    exit $STATUS
fi
echo "Done."

# Install munged
echo "Downloading and buildling munged..."
mkdir -p temp/munge \
&& cd temp/ \
&& wget -O munge.tar.gz $MUNGE_URL \
&& tar -zxf munge.tar.gz -C munge/ --strip-components=1 \
&& cd munge \
&& ./configure --prefix=/usr --sysconfdir=/etc --localstatedir=/var --with-crypto-lib=openssl \
&& make \
&& make install \
&& chown -R slurm:slurm /etc/munge \
    /var/lib/munge \
    /var/log/munge \
    /var/run/munge \
&& mkdir -p /etc/munge \
&& cd ../.. \
&& cp /vagrant/munge.key /etc/munge/munge.key \
&& chown slurm:slurm /etc/munge/munge.key \
&& chmod 400 /etc/munge/munge.key

STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "An error occurred while installing munge: ${STATUS}"
    exit $STATUS
fi
echo "Done."

# Install slurmctld
echo "Downloading and buildling slurm..."
mkdir -p temp/slurm \
&& cd temp/ \
&& wget -O slurm.tar.bz2 $SLURM_URL \
&& tar --bzip -xf slurm.tar.bz2 -C slurm/ --strip-components=1 \
&& cd slurm \
&& ./configure \
&& make \
&& make install \
&& mkdir -p /var/spool/slurm/slurmd \
&& chown -R slurm:slurm /var/spool/slurm \
&& cd ../.. \
&& cp /vagrant/slurm.conf /usr/local/etc/slurm.conf

STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "An error occurred while installing slurm: ${STATUS}"
    exit $STATUS
fi
echo "Done."