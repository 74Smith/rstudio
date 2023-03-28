#!/usr/bin/env bash

# No reason to continue if no version provided
if [ -z "$1" ]
then
  echo "No desktop version provided, aborting"
  exit 22
fi

pro_ver=$1
if [[ ! $pro_ver =~ ^[0-9]{4}\.[0-9]{2}\.[0-9]+\+[0-9]+\.pro[0-9]+$ ]]; then
 echo "Invalid version; use YEAR.MONTH.PATCH+BUILD.proSUFFIX"
 exit 1
fi

os_ver=$(echo $pro_ver | sed 's/\.pro[0-9]*//')

# Change any + to -
pro_ver=$(echo $pro_ver | sed 's/+/-/g')
os_ver=$(echo $os_ver | sed 's/+/-/g')

# DRY_RUN passed as parameter to Jenkins job. Defaults to the string "false"
if [[ $DRY_RUN = "true" ]]
then
  DRY_RUN_FLAG="--dry-run"
else
  DRY_RUN_FLAG=""
fi

AWS_S3_PREFIX="https://s3.amazonaws.com/rstudio-ide-build/"

# RSTUDIO_SUFFIX and RSTUDIO_REPO shoud be the same length, and order
# matters. The first lists the binary to download, and the second lists the
# repo to upload to. For 2022.02.02, debian10, ubuntu18 and ubuntu20 use the same binary
# which is why we download the bionic binary 3x in the first list, and then
# upload it to 3 different repos in the second list.
#
# This may need to be tweaked each release as we add/drop/change binary/OS support
RSTUDIO_SUFFIX=(
  # OS Desktop
  "electron/bionic/amd64/rstudio-$os_ver-amd64.deb" #debian10
  "electron/bionic/amd64/rstudio-$os_ver-amd64.deb" #ubuntu18
  "electron/bionic/amd64/rstudio-$os_ver-amd64.deb" #ubuntu20
  "electron/jammy/amd64/rstudio-$os_ver-amd64.deb"
  "electron/centos7/x86_64/rstudio-$os_ver-x86_64.rpm"
  "electron/rhel8/x86_64/rstudio-$os_ver-x86_64.rpm"
  "electron/rhel9/x86_64/rstudio-$os_ver-x86_64.rpm"
  "electron/opensuse15/x86_64/rstudio-$os_ver-x86_64.rpm"
  # OSS
  "server/bionic/amd64/rstudio-server-$os_ver-amd64.deb" #debian10
  "server/bionic/amd64/rstudio-server-$os_ver-amd64.deb" #ubuntu18
  "server/bionic/amd64/rstudio-server-$os_ver-amd64.deb" #ubuntu20
  "server/jammy/amd64/rstudio-server-$os_ver-amd64.deb"
  "server/centos7/x86_64/rstudio-server-rhel-$os_ver-x86_64.rpm"
  "server/rhel8/x86_64/rstudio-server-rhel-$os_ver-x86_64.rpm"
  "server/rhel9/x86_64/rstudio-server-rhel-$os_ver-x86_64.rpm"
  "server/opensuse15/x86_64/rstudio-server-$os_ver-x86_64.rpm"
  # Desktop Pro
  "desktop/bionic/amd64/rstudio-pro-$pro_ver-amd64.deb" #debian10
  "desktop/bionic/amd64/rstudio-pro-$pro_ver-amd64.deb" #ubuntu18
  "desktop/bionic/amd64/rstudio-pro-$pro_ver-amd64.deb" #ubuntu20
  "desktop/jammy/amd64/rstudio-pro-$pro_ver-amd64.deb"
  "desktop/centos7/x86_64/rstudio-pro-$pro_ver-x86_64.rpm"
  "desktop/rhel8/x86_64/rstudio-pro-$pro_ver-x86_64.rpm"
  "desktop/rhel9/x86_64/rstudio-pro-$pro_ver-x86_64.rpm"
  "desktop/opensuse15/x86_64/rstudio-pro-$pro_ver-x86_64.rpm"
  # Workbench
  "server/bionic/amd64/rstudio-workbench-$pro_ver-amd64.deb" #debian10
  "server/bionic/amd64/rstudio-workbench-$pro_ver-amd64.deb" #ubuntu18
  "server/bionic/amd64/rstudio-workbench-$pro_ver-amd64.deb" #ubuntu20
  "server/jammy/amd64/rstudio-workbench-$pro_ver-amd64.deb"
  "server/centos7/x86_64/rstudio-workbench-rhel-$pro_ver-x86_64.rpm"
  "server/rhel8/x86_64/rstudio-workbench-rhel-$pro_ver-x86_64.rpm"
  "server/rhel9/x86_64/rstudio-workbench-rhel-$pro_ver-x86_64.rpm"
  "server/opensuse15/x86_64/rstudio-workbench-$pro_ver-x86_64.rpm"
)

RSTUDIO_REPO=(
  # OS Desktop
  "rstudio/open/debian/buster"
  "rstudio/open/ubuntu/bionic"
  "rstudio/open/ubuntu/focal"
  "rstudio/open/ubuntu/jammy"
  "rstudio/open/el/7"
  "rstudio/open/el/8"
  "rstudio/open/el/9"
  "rstudio/open/opensuse/15.4"
  # OSS
  "rstudio/open/debian/buster"
  "rstudio/open/ubuntu/bionic"
  "rstudio/open/ubuntu/focal"
  "rstudio/open/ubuntu/jammy"
  "rstudio/open/el/7"
  "rstudio/open/el/8"
  "rstudio/open/el/9"
  "rstudio/open/opensuse/15.4"
  # Desktop Pro
  "rstudio/pro/debian/buster"
  "rstudio/pro/ubuntu/bionic"
  "rstudio/pro/ubuntu/focal"
  "rstudio/pro/ubuntu/jammy"
  "rstudio/pro/el/7"
  "rstudio/pro/el/8"
  "rstudio/pro/el/9"
  "rstudio/pro/opensuse/15.4"
  # Workbench
  "rstudio/pro/debian/buster"
  "rstudio/pro/ubuntu/bionic"
  "rstudio/pro/ubuntu/focal"
  "rstudio/pro/ubuntu/jammy"
  "rstudio/pro/el/7"
  "rstudio/pro/el/8"
  "rstudio/pro/el/9"
  "rstudio/pro/opensuse/15.4"
)

if [ ! ${#RSTUDIO_SUFFIX[@]} -eq ${#RSTUDIO_REPO[@]} ]; then
 echo "RSTUDIO_SUFFIX and RSTUDIO_REPO shoud be the same length"
 exit 1
fi

len=${#RSTUDIO_SUFFIX[@]}

for (( i=0; i<$len; i++ ));
do
  # Use the entry to get the downloaded filename
  ENTRY=${RSTUDIO_SUFFIX[$i]}
  FILENAME=$( echo $AWS_S3_PREFIX$ENTRY | sed 's|.*/||')
  # determine repo type (RPM or DEB)
  TYPE=$( echo $ENTRY | sed 's/.*\.//' )

  # Remove any potential conflicting files and download
  rm -rf rstudio*.*

  # --no-verbose to hide progress bar that makes log files ugly, but still show
  # the download link used and the file it was saved to
  wget --no-verbose $AWS_S3_PREFIX$ENTRY

  # Upload to the repository if wget actually downloaded something
  if test -f "$FILENAME"; then
    cloudsmith push $TYPE --verbose $DRY_RUN_FLAG ${RSTUDIO_REPO[$i]} $FILENAME
  else
    echo "$AWS_S3_PREFIX$ENTRY: Bad URL"
  fi

done
