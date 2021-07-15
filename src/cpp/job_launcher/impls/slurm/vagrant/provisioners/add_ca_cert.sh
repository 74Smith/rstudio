#!/bin/bash

if [[ ! -z $1 ]]; then
    COMMAND_START="ssh"
    if [[ -z $2 ]]; then
        echo "Warning: no SSH key specified."
    else
        COMMAND_START=" ${COMMAND_START} -i $2"
    fi
    COMMAND_START="${COMMAND_START} ubuntu@$1"
fi

echo "Creating the folder..."
$COMMAND_START sudo mkdir -p /usr/local/share/ca-certificates/rsp/
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to create a folder for the ca-certificate: $STATUS"
    exit $STATUS
fi
$COMMAND_START sudo chmod 755 /usr/local/share/ca-certificates/rsp/
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to set correct permissions on ca-certificate folder: $STATUS"
    exit $STATUS
fi
echo "Done."

CERTFILE="slurm_cluster.crt"
ls $CERTFILE 1> /dev/null 2> /dev/null
if [[ $? -ne 0 ]]; then
    echo "Unable to find the ca-certificate file."
    exit 1
elif [[ ! -z $COMMAND_START ]]; then
    echo "Copying ca-certificate file to remote machine..."
    scp -i $2 $CERTFILE ubuntu@$1:/rstudio/$CERTFILE
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Failed to copy ca-certificate to $1: $STATUS"
        exit $STATUS
    fi

    CERTFILE=/rstudio/$CERTFILE
    echo "Done."
fi

$COMMAND_START sudo cp $CERTFILE /usr/local/share/ca-certificates/rsp/
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to copy the ca-certificate to the correct folder: $STATUS"
    exit $STATUS
fi
$COMMAND_START sudo chmod 644 /usr/local/share/ca-certificates/rsp/slurm_cluster.crt
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to set the correct permissions on the ca-certificate to the: $STATUS"
    exit $STATUS
fi

$COMMAND_START sudo update-ca-certificates
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Failed to update the ca-certificate repository: $STATUS"
    exit $STATUS
fi

