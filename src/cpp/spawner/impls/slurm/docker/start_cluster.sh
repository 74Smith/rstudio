#!/bin/bash

# Script requirements ==============================================================================
docker -v
if [[ $? -eq 127 ]]; then
    echo "This script requires Docker. Please install Docker and retry."
    exit 1
fi

# Arguments ========================================================================================
SLURM_V=17.11.9-2
SLURM_MD5=f0d0fbc730a0f7d1fa02081e2c514ee8
MUNGE_V=0.5.13
IP_INTERFACE=""
NODE_COUNT=1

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
        "IP_INTERFACE")
            IP_INTERFACE=${kvPair[1]}
            ;;
        "NODE_COUNT")
            NODE_COUNT=expr ${kvPair[1]} + 0
            STATUS = $?
            if [[ $STATUS -ne 0 ]]; then
                echo "Error: Invalid NODE_COUNT argument (${kvPair[1]}). NODE_COUNT must be an integer"
                exit $STATUS
            fi
            ;;
        "help")
            echo "Usage: ./start_cluster.sh [OPTIONS]"
            echo "  OPTIONS:"
            echo "      help                Display this menu."
            echo "      slurm_v             The slurm version to use. If this is set, \"slurm_md5\" is required. Default: 17.11.9-2."
            echo "      slurm_md5           The MD5 of the tarball for the specified slurm version. Required if \"slurm_v\" is set." 
            echo "      munge_v             The specified Munge version. Must be compatible with \"slurm_v\". Default: 0.5.13." 
            echo "      ip_interface        The name of the IP interface for the host (e.g. eth0). This can be found by running `ip`. Defaultly searches through eth0, eth1, en0 and en1."
            echo "      node_count          The desired number of slurm nodes. If the cluster is already running, use ./add_node.sh image=<image> node_count=<node count> to add more nodes. Default: 1."
            ;;
        *)
            echo "Warning: Unknown argument (${kvPair[0]}=${kvPair[1]}). Skipping."
    esac
    shift
done    
shopt -s casematch

# Constants ========================================================================================
SLURM_URL="https://download.schedmd.com/slurm/slurm-${SLURM_V}.tar.bz2"
MUNGE_URL="https://github.com/dun/munge/archive/munge-${MUNGE_V}.tar.gz"

# Create The Cluster ===============================================================================
echo "Starting Slurm Cluster =================================================================================="

# Look for the slurm user.
echo "Checking for slurm user..."
id -u slurm
if [[ $? -ne 0 ]]; then
    echo "No slurm user. Creating..."
    useradd -ms /bin/bash slurm
    STATUS=$?
    if [[ $? -ne 0]]; then
        echo "Unable to create slurm user: ${STATUS}. Stopping."
        exit $STATUS
fi
echo "Done."

# Get the IP address to use later
"Getting IP address..."
IP_INTS=("eth0" "eth1" "en0" "en1")
if [[ IP_INTERFACE -ne "" ]]; then
    IP_INTS = ($IP_INTERFACE)
fi
I=0
STATUS=1
while [[ I -lt ${#IP_INTS[@]} && $STATUS -ne 0 ]]; do
    IPADDR=$(ip -4 -o addr | grep ${IP_INTS[${I}]} | awk '{ match($0, /inet/); split(substr($0, RSTART + RLENGTH), a, " "); split(a[1], b, "/"); print b[1] }')
done

if [[ $STATUS -ne 0 ]]; then
    echo "Failed to retrieve the IP address to use: ${STATUS}"
    exit $STATUS
fi

# Install packages required for installing munge and slurm
echo "Checking for needed packages..."
TO_INSTALL = ()

echo -n "   wget..."
wget
if [[ $? -eq 127 ]]; then
    echo " not found"
    TO_INSTALL+=("wget")
else
    echo " found"
fi

echo -n "  openssl..."
find / -name libssl* | grep libssl
if [[ $? -ne 0 ]]; then
    echo " not found"
    TO_INSTALL+=("libssl-dev")
else
    echo " found"
fi

echo -n "   python..."
python --version
if [[ $? -eq 127 ]]; then
    echo " not found"
    TO_INSTALL+=("python")
else
    echo " found"
fi

echo -n "   bzip2..."
bzip2 --version
if [[ $? -eq 127 ]]; then
    echo " not found"
    TO_INSTALL+=("bzip2")
else
    echo " found"
fi

echo -n "   make..."
make -v
if [[ $? -eq 127 ]]; then
    echo " not found"
    TO_INSTALL+=("make")
else
    echo " found"
fi

echo -n "   gcc..."
make -v
if [[ $? -eq 127 ]]; then
    echo " not found"
    TO_INSTALL+=("gcc")
else
    echo " found"
fi

if [[ ${#TO_INSTALL[@]} -gt 0 ]]; then
    "Installing ${TO_INSTALL[@]}..."
    apt-get install -y ${TO_INSTALL[@]}

    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "An error occurred while installing packages (${TO_INSTALL[@]}): ${STATUS}"
        exit $STATUS
    fi
else
    echo "Nothing to install."
fi
echo "Done."

# Install munge.
echo "Checking for munged..."
INSTALLED_MUNGE_V=$(/usr/sbin/munged --version | awk '{ split($1, a, "-"); print a[2] }')
STATUS=$?
DO_INSTALL=false
if [[ $STATUS -eq 127 ]]; then
    echo "No munged. Installing..."
    DO_INSTALL=true
fi
if [[ $INSTALLED_MUNGE_V -ne $MUNGE_V ]]; then
    echo "Wrong munge version: found ${INSTALLED_MUNGE_V}, wanted ${MUNGE_V}. Updating..."
    DO_INSTALL=true 
fi
if [[ $DO_INSTALL ]]; then
    # Clean up the old directory if it exists
    rm -rf temp/munge

    echo "Downloading and buidling munged..."
    mkdir -p temp/munge \
    && cd temp/ \
    && wget -O munge.tar.gz $MUNGE_URL \
    && tar -zxf munge.tar.gz -C munge/ --strip-components=1 \
    && cd munge \
    && ./configure --prefix=/usr --sysconfdir=/etc --localstatedir=/var --with-crypto-lib=openssl \
    && make \
    && make install \
    && chown -R slurm /etc/munge \
        /var/lib/munge \
        /var/log/munge \
        /var/run/munge \
    && mkdir -p /etc/munge \
    && cd ../.. \
    && cp container-contents/munge.key /etc/munge/munge.key \
    && chmod 400 /etc/munge/munge.key

    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "An error occurred while installing munge: ${STATUS}"
        exit $STATUS
    fi
fi
echo "Done."

echo "Starting munged..."
/etc/init.d/munge status
if [[ $? -ne 0 ]]; then
    su -c "/etc/init.d/munge start" slurm
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Failed to start munged: ${STATUS}"
        exit $STATUS
    fi
fi

# Update the slurm.conf file
"Updating slurm.conf..."
cat slurm-template.conf | awk '{ gsub(/%IP%/, $0); print }' > container-contents/slurm.conf
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to create slurm.conf: ${STATUS}"
    exit $STATUS
fi

# Install slurm.
echo "Checking for slurm..."
INSTALLED_SLURM_V=$(slurmctld -V | awk 'print $2 }')
STATUS=$?
DO_INSTALL=false
if [[ $STATUS -eq 127 ]]; then
    echo "No slurm. Installing..."
    DO_INSTALL=true
fi
if [[ $INSTALLED_SLURM_V -ne $SLURM_V ]]; then
    echo "Wrong slurm version: found ${INSTALLED_SLURM_V}, wanted ${SLURM_V}. Updating..."
    DO_INSTALL=true 
fi
if [[ $DO_INSTALL ]]; then
    # Cleanup the old directory, if it exists
    rm -rf temp/slurm

    echo "Downloading and buidling slurm..."
    mkdir -p temp/slurm \
    && cd temp/ \
    && wget -O slurm.tar.bz2 $SLURM_URL \
    && tar --bzip -xf slurm.tar.bz2 -C slurm/ --strip-components=1 \
    && cd slurm \
    && ./configure \
    && make \
    && make install \
    && mkdir -p /var/spool/slurm/slurmd \
    && chown -R slurm /var/spool/slurm \
    && cd ../.. \
    && cp container-contents/slurm.conf /usr/local/etc/slurm.conf

    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "An error occurred while installing slurm: ${STATUS}"
        exit $STATUS
    fi
fi
echo "Done."

# Clean up temp
rm -rf temp/

# Run slurmctld
echo "Checking if slurmctld is running..."
ps aux | grep slurmctld | grep -v grep
if [[ $? -eq 0 ]]; then
    # slurmctld is running, try restarting it
    echo "Found a running instance. Checking status..."
    SLURM_STATE=$(scontrol ping | awk '{ print $NF }' | awk -F/ '{ print $1 }')
    
    if [[ SLURM_STATE -eq "DOWN" ]]; then
        echo "slurmctld is not responding. Attempting to re-run it..."
        # The control daeomon isn't responding, try restarting.
        SLURM_PID=$(cat /var/spool/slurm/LOG_slurmctld.pid)
        if [[ $? -ne 0 ]]; then
            echo "Unable to find the PID of the unresponsive slurm control daemon."
            exit 1
        fi

        kill -9 $SLURM_PID
        if [[ $? -ne 0 ]]; then
            echo "Unable to kill the unresponsive slurm control daemon."
            exit 1
        fi

        su -c slurmctld slurm
        STATUS=$?
        if [[ $STATUS -ne 0 ]]; then
            echo "Unable to start slurmctld: ${STATUS}"
            exit $STATUS
        fi
    else
        "slurmctld is responsive. Attempting reconfigure..."
        su -c 'scontrol reconfigure' slurm
        STATUS=$?
        if [[ $STATUS -ne 0 ]]; then
            echo "Faile to reconfigure slurmctld: ${STATUS}"
            exit $STATUS
        fi
    fi
else
    echo "slurmctld is not running. Attempting to start it..."
    su -c slurmctld slurm
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Unable to start slurmctld: ${STATUS}"
        exit $STATUS
    fi
fi

# Check the state of slurmctld to make sure it started    
SLURM_STATE=$(scontrol ping | awk '{ print $NF }' | awk -F/ '{ print $1 }')
if [[ $SLURM_STATE -ne "UP" ]]; then
    echo "slurmctld did not start correctly. Current state: ${SLURM_STATE}"
    exit 1
fi

# Build the docker file.
echo "Building the docker image..."
SLURM_UID=$(id -u slurm)
SLURM_GID=$(id -g slurm)
IMAGE_NAME="slurm_node:s${SLURM_V}-m${MUNGE_V}"

docker build ./ \
    --build-arg SLURM_V=$SLURM_V \
    --build-arg SLURM_MD5=$SLURM_MD5 \
    --build-arg MUNGE_V=$MUNGE_V \
    --build-arg SLURM_UID=$SLURM_UID \
    --build-arg SLURM_GID=$SLURM_GID \
    --tag $IMAGE_NAME
STATUS=$?
if [[ STATUS -ne 0 ]]; then
    echo "Failed to build node docker image: ${STATUS}"
    exit $STATUS
fi

# Add nodes.
exit $(./add_node.sh image=${IMAGE_NAME} node_count=${NODE_COUNT})