#!/bin/bash
if [[ -z $1 ]]; then
    echo "Error: User start UID not specified."
    exit 1
else
    FIRST_UID=$1
fi

[[ -z $2 ]] && SKIP_SERVICE_USRS=0 || SKIP_SERVICE_USRS=$2

"Installing mkpasswd..."
apt-get install -y whois

# Make the home directory root
echo "Creating home directory root..."
mkdir -p /rstudio-test/slurm/home
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Cannot make the directory."
    exit $STATUS
fi
echo "Done."

if  [[ $SKIP_SERVICE_USRS -eq 0 ]]; then
    # Create slurm user.
    echo "Creating slurm service user..."
    groupadd -g 1020 slurm
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Unable to create a user group for the slurm user: $STATUS"
        exit $STATUS
    fi

    useradd --base-dir /rstudio-test/slurm/home --create-home -g 1020 -u 1020 -r slurm -p `mkpasswd slurm`
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Unable to create the slurm user: $STATUS"
        exit $STATUS
    fi

    echo "%vagrant ALL=NOPASSWD:ALL" | tee -a /etc/sudoers.d/vagrant
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Unable to update vagrant user password rules: $STATUS"
        exit $STATUS
    fi
    echo "Done."

    # Setup password for root
    echo "Setting up password for root..."
    echo "root:root" | chpasswd 
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Unable to change the password for root user."
        exit $STATUS
    fi
    echo "Done."
fi

# Parse the users file
USRS_FILE='/rstudio/slurmusers.txt'
ls $USRS_FILE
if [[ $? -ne 0 ]]; then
    USRS_FILE='slurmusers.txt'
fi
ls $USRS_FILE
STATUS=$?
if [[ $STATUS -ne 0 ]]; then
    echo "Unable to find the slurm users file 'slurmusers.txt'"
    exit $STATUS
fi

# Create additional requested users
EXTRA_USERS=($(cat $USRS_FILE | tr "\n" " "))
mkdir -p /rstudio-test/slurm/home
ID=$FIRST_UID

# Check for the group and create it if it doesn't exist.
GROUP=($(getent group slurmusers | tr ":" " "))

echo "Creating slurmusers group..."
if [[ ${#GROUP[@]} -eq 0 ]]; then
    groupadd -g $FIRST_UID slurmusers
    STATUS=$?
    if [[ $STATUS -ne 0 ]]; then
        echo "Error: Unable to create the slurmusers group."
        exit $STATUS
    fi
elif [[ ${GROUP[2]} -ne $FIRST_UID ]]; then
    echo "Error: slurmusers group already exists with different ID. Expected: $FIRST_UID, Actual: ${GROUP[2]}."
    exit 1
else
    echo "Info: slurmusers group already exists."
fi
echo "Done."

for USER in ${EXTRA_USERS[@]}; do
    # Check for the user and create it if it doesn't exist.
    echo "Creating user $USER..."
    USER_DETAILS=($(getent passwd $USER | tr ":" " "))
    if [[ ${#USER_DETAILS[@]} -eq 0 ]]; then
        useradd --base-dir /rstudio-test/slurm/home --create-home -g $FIRST_UID -u $ID $USER -p `mkpasswd $USER`
        STATUS=$?
        if [[ $STATUS -ne 0 ]]; then
            echo "Error: Unable to create the $USER user: $STATUS"
            exit $STATUS
        fi
    elif [[ ${USER_DETAILS[2]} -ne $ID ]]; then
        echo "Error: User $USER already exists with UID ${USER_DETAILS[2]}. Expected UID: $ID"
        exit 1
    elif [[ ${USER_DETAILS[4]} != "/rstudio-test/slurm/home/$USER" ]]; then
        echo "Error: User $USER already exists with invalid home path: ${USER_DETAILS[4]}. Expected: /rstudio-test/slurm/home/$USER"
        exit 1
    else
        echo "Info: User $USER already exists."
    fi
    echo "Done."
    ((ID++))
done