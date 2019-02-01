#!/bin/bash
SRC_DIR="/rstudio/"
DEST_DIR="/usr/lib/rstudio-server/bin/"
CONFIG_DEST_DIR="/etc/rstudio/"

SLURM_BIN="rstudio-slurm-launcher"
SLURM_SYM="SLURM_LAUNCHER.cbp"
LAUNCHER_CONF="launcher.conf"
SLURM_CONF="launcher.slurm.conf"
SLURM_PROFILES_CONF="launcher.slurm.profiles.conf"

# Copy the bin
echo "Copying $SLURM_BIN to $DEST_DIR"
cp -f $SRC_DIR$SLURM_BIN $DEST_DIR
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Error: Cannot copy $SLURM_BIN."
    exit $STATUS
fi
echo "Done."

# Copy the symbols
ls $SRC_DIR$SLURM_SYM
if [[ $? -eq 0 ]]; then
    echo "Copying $SLURM_SYM to $DEST_DIR"
    cp -f $SRC_DIR$SLURM_SYM $DEST_DIR
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Error: Cannot copy $SLURM_SYM."
        exit $STATUS
    fi
    echo "Done."
fi

# Copy the launcher conf
echo "Copying $LAUNCHER_CONF to $CONFIG_DEST_DIR"
cp -f $SRC_DIR$LAUNCHER_CONF $CONFIG_DEST_DIR
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Error: Cannot copy $LAUNCHER_CONF."
    exit $STATUS
fi
echo "Done."

# Copy the slurm conf
echo "Copying $SLURM_CONF to $CONFIG_DEST_DIR"
cp -f $SRC_DIR$SLURM_CONF $CONFIG_DEST_DIR
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Error: Cannot copy $SLURM_CONF."
    exit $STATUS
fi
echo "Done."

ls $SRC_DIR$SLURM_PROFILES_CONF
if [[ $? -eq 0 ]]; then
    echo "Copying $SLURM_PROFILES_CONF to $CONFIG_DEST_DIR"  
    cp -f $SRC_DIR$SLURM_PROFILES_CONF $CONFIG_DEST_DIR
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Error: Cannot copy $SLURM_PROFILES_CONF."
        exit $STATUS
    fi
    echo "Done."
fi
