#!/bin/bash

TYPE=$1
VERSION=$2

if [ -z "$TYPE" ] || [ -z "$VERSION" ]; then
   echo -e "Updates latest Docker Hub tags with the correct official RSP version number"
   echo -e "Usage: tag-image-versions.sh [type (latest or preview)] [version]"
   exit 1
fi

images=(debian9 trusty opensuse42 centos6 centos7 bionic)

sudo docker login
echo ""

for i in ${images[@]}; do
   FROM_IMAGE="rstudio/r-session-base:$i-$TYPE"
   TO_IMAGE="rstudio/r-session-base:$i-$VERSION"

   echo "Pulling $FROM_IMAGE"
   sudo docker pull "$FROM_IMAGE"
   echo ""

   echo "Tagging image $FROM_IMAGE as $TO_IMAGE"
   sudo docker tag "$FROM_IMAGE" "$TO_IMAGE"
   echo ""

   echo "Pushing image $TO_IMAGE to Docker Hub"
   sudo docker push "$TO_IMAGE"
   echo ""

   echo "Removing local images for $FROM_IMAGE"
   sudo docker rmi "$TO_IMAGE"
   sudo docker rmi "$FROM_IMAGE"
   echo ""
done

