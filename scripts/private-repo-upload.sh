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
# repo to upload to. Ubuntu and debian use the same binary, so you might see
# the same binary listed twice in RSTUDIO_SUFFIX
#
# This may need to be tweaked each release as we add/drop/change binary/OS
# support. Since the jenkins job is a multi-branch pipeline, you can edit
# this script directly in whichever branch you need to change.
RSTUDIO_SUFFIX=(
  # OS Desktop
  "electron/focal/amd64/rstudio-$os_ver-amd64.deb" #debian10
  "electron/focal/amd64/rstudio-$os_ver-amd64.deb" #ubuntu20
  "electron/jammy/amd64/rstudio-$os_ver-amd64.deb" #debian12
  "electron/jammy/amd64/rstudio-$os_ver-amd64.deb" #ubuntu22
  "electron/jammy/amd64/rstudio-$os_ver-amd64.deb" #ubuntu24
  "electron/rhel8/x86_64/rstudio-$os_ver-x86_64.rpm"
  "electron/rhel9/x86_64/rstudio-$os_ver-x86_64.rpm"
  "electron/opensuse15/x86_64/rstudio-$os_ver-x86_64.rpm" #opensuse15.4
  "electron/opensuse15/x86_64/rstudio-$os_ver-x86_64.rpm" #opensuse15.5
  "electron/opensuse15/x86_64/rstudio-$os_ver-x86_64.rpm" #opensuse15.6
  # OSS
  "server/focal/amd64/rstudio-server-$os_ver-amd64.deb" #debian10
  "server/focal/amd64/rstudio-server-$os_ver-amd64.deb" #ubuntu20
  "server/jammy/amd64/rstudio-server-$os_ver-amd64.deb" #debian12
  "server/jammy/amd64/rstudio-server-$os_ver-amd64.deb" #ubuntu22
  "server/jammy/amd64/rstudio-server-$os_ver-amd64.deb" #ubuntu24
  "server/rhel8/x86_64/rstudio-server-rhel-$os_ver-x86_64.rpm"
  "server/rhel9/x86_64/rstudio-server-rhel-$os_ver-x86_64.rpm"
  "server/opensuse15/x86_64/rstudio-server-$os_ver-x86_64.rpm" #opensuse15.4
  "server/opensuse15/x86_64/rstudio-server-$os_ver-x86_64.rpm" #opensuse15.5
  "server/opensuse15/x86_64/rstudio-server-$os_ver-x86_64.rpm" #opensuse15.6
  # Desktop Pro
  "electron/focal/amd64/rstudio-pro-$pro_ver-amd64.deb" #debian10
  "electron/focal/amd64/rstudio-pro-$pro_ver-amd64.deb" #ubuntu20
  "electron/jammy/amd64/rstudio-pro-$pro_ver-amd64.deb" #debian12
  "electron/jammy/amd64/rstudio-pro-$pro_ver-amd64.deb" #ubuntu22
  "electron/jammy/amd64/rstudio-pro-$pro_ver-amd64.deb" #ubuntu24
  "electron/rhel8/x86_64/rstudio-pro-$pro_ver-x86_64.rpm"
  "electron/rhel9/x86_64/rstudio-pro-$pro_ver-x86_64.rpm"
  "electron/opensuse15/x86_64/rstudio-pro-$pro_ver-x86_64.rpm" #opensuse15.4
  "electron/opensuse15/x86_64/rstudio-pro-$pro_ver-x86_64.rpm" #opensuse15.5
  "electron/opensuse15/x86_64/rstudio-pro-$pro_ver-x86_64.rpm" #opensuse15.6
  # Workbench
  "server/focal/amd64/rstudio-workbench-$pro_ver-amd64.deb" #debian10
  "server/focal/amd64/rstudio-workbench-$pro_ver-amd64.deb" #ubuntu20
  "server/jammy/amd64/rstudio-workbench-$pro_ver-amd64.deb" #debian12
  "server/jammy/amd64/rstudio-workbench-$pro_ver-amd64.deb" #ubuntu22
  "server/jammy/amd64/rstudio-workbench-$pro_ver-amd64.deb" #ubuntu24
  "server/rhel8/x86_64/rstudio-workbench-rhel-$pro_ver-x86_64.rpm"
  "server/rhel9/x86_64/rstudio-workbench-rhel-$pro_ver-x86_64.rpm"
  "server/opensuse15/x86_64/rstudio-workbench-$pro_ver-x86_64.rpm" #opensuse15.4
  "server/opensuse15/x86_64/rstudio-workbench-$pro_ver-x86_64.rpm" #opensuse15.5
  "server/opensuse15/x86_64/rstudio-workbench-$pro_ver-x86_64.rpm" #opensuse15.6
)

RSTUDIO_REPO=(
  # OS Desktop
  "posit/open/debian/buster"
  "posit/open/ubuntu/focal"
  "posit/open/debian/bookworm"
  "posit/open/ubuntu/jammy"
  "posit/open/ubuntu/noble"
  "posit/open/el/8"
  "posit/open/el/9"
  "posit/open/opensuse/15.4"
  "posit/open/opensuse/15.5"
  "posit/open/opensuse/15.6"
  # OSS
  "posit/open/debian/buster"
  "posit/open/ubuntu/focal"
  "posit/open/debian/bookworm"
  "posit/open/ubuntu/jammy"
  "posit/open/ubuntu/noble"
  "posit/open/el/8"
  "posit/open/el/9"
  "posit/open/opensuse/15.4"
  "posit/open/opensuse/15.5"
  "posit/open/opensuse/15.6"
  # Desktop Pro
  "posit/pro/debian/buster"
  "posit/pro/ubuntu/focal"
  "posit/pro/debian/bookworm"
  "posit/pro/ubuntu/jammy"
  "posit/pro/ubuntu/noble"
  "posit/pro/el/8"
  "posit/pro/el/9"
  "posit/pro/opensuse/15.4"
  "posit/pro/opensuse/15.5"
  "posit/pro/opensuse/15.6"
  # Workbench
  "posit/pro/debian/buster"
  "posit/pro/ubuntu/focal"
  "posit/pro/debian/bookworm"
  "posit/pro/ubuntu/jammy"
  "posit/pro/ubuntu/noble"
  "posit/pro/el/8"
  "posit/pro/el/9"
  "posit/pro/opensuse/15.4"
  "posit/pro/opensuse/15.5"
  "posit/pro/opensuse/15.6"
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
