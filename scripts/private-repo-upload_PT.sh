#!/usr/bin/env bash

RSTUDIO_DESKTOP_VERSION=$1

# No reason to continue if no version provided
if [ -z "$RSTUDIO_DESKTOP_VERSION" ]
then
  echo "No desktop version provided, aborting"
  exit 22
fi

# Change any + to -
RSTUDIO_DESKTOP_VERSION=$(echo $RSTUDIO_DESKTOP_VERSION | sed 's/+/-/g')

# DRY_RUN passed as parameter to Jenkins job. Defaults to the string "false"
if [[ $DRY_RUN = "true" ]]
then
  DRY_RUN_FLAG="--dry-run"
else
  DRY_RUN_FLAG=""
fi

AWS_S3_PREFIX="https://s3.amazonaws.com/rstudio-ide-build/"

# RSTUDIO_DESKTOP_SUFFIX and RSTUDIO_REPO shoud be the same length, and order
# matters. The first lists the binary to download, and the second lists the
# repo to upload to. For 2022.02, debian10, ubuntu18 and ubuntu20 use the same binary
# which is why we download the bionic binary 3x in the first list, and then
# upload it to 3 different repos in the second list.
#
# This may need to be tweaked each release as we add/drop/change binary/OS support
RSTUDIO_DESKTOP_SUFFIX=(
  "desktop/debian9/x86_64/rstudio-$RSTUDIO_DESKTOP_VERSION-amd64.deb"
  "desktop/bionic/amd64/rstudio-$RSTUDIO_DESKTOP_VERSION-amd64.deb"
  "desktop/bionic/amd64/rstudio-$RSTUDIO_DESKTOP_VERSION-amd64.deb"
  "desktop/bionic/amd64/rstudio-$RSTUDIO_DESKTOP_VERSION-amd64.deb"
  "desktop/jammy/amd64/rstudio-$RSTUDIO_DESKTOP_VERSION-amd64.deb"
  "desktop/centos7/x86_64/rstudio-$RSTUDIO_DESKTOP_VERSION-x86_64.rpm"
  "desktop/rhel8/x86_64/rstudio-$RSTUDIO_DESKTOP_VERSION-x86_64.rpm"
)

RSTUDIO_REPO=(
  "rstudio/beta/debian/stretch"
  "rstudio/beta/debian/buster"
  "rstudio/beta/ubuntu/bionic"
  "rstudio/beta/ubuntu/focal"
  "rstudio/beta/ubuntu/jammy"
  "rstudio/beta/el/7"
  "rstudio/beta/el/8"
)

len=${#RSTUDIO_DESKTOP_SUFFIX[@]}

for (( i=0; i<$len; i++ ));
do
  # Use the entry to get the downloaded filename
  ENTRY=${RSTUDIO_DESKTOP_SUFFIX[$i]}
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
