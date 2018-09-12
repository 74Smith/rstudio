#!/bin/bash

skipCompile=false
scriptDir="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
rspDir=$(readlink -e $scriptDir/../../../../../../)
rpm=$rspDir/docker/package/rstudio-server-rhel-pro-99.9.9-x86_64-debug.rpm
while getopts 'r:s' arg; do
  case $arg in
    r) rpm=$OPTARG ;;
    s) skipCompile=true ;;
    *) error "Unexpected option $arg" ;;
  esac
done

rpmName=$(basename $rpm)
rpmDir=$(dirname $rpm)

# build RPM by running docker-compile
if [ $skipCompile = false ]; then
   read -sp 'Enter github credentials [username:password]: ' DOCKER_GITHUB_LOGIN
   echo
   export DOCKER_GITHUB_LOGIN

   cd $rspDir/docker
   sudo -E ./docker-compile.sh centos6-x86_64 server
fi

# ensure that the RPM was generated
if [ ! -f $rpm ]; then
   echo "Specified RPM $rpm does not exist!"
   exit 1 
fi

# mount docker subdir into minikube VM
echo "Mounting docker subdir into minikube..."
minikube mount $scriptDir:/docker &
sleep 5

# mount rpm into the minikube VM
echo "Mounting $rpmDir to /docker/build on minikube..."
minikube mount $rpmDir:/docker/build &
sleep 5

# build the image
echo "Building docker image with package /docker/build/$rpmName"
echo "cd /docker && docker build -t rstudio:session-local-build -f ./Dockerfile.rsp-session-local-build " \
      "--build-arg RSP_PACKAGE_PATH=build/$rpmName . ; exit" | minikube ssh

# cancel the minikube mounts
kill %1
kill %2
