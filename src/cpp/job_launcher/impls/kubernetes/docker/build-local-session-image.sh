#!/bin/bash
set -e

skipCompile=false
scriptDir="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
rspDir=$(readlink -e $scriptDir/../../../../../../)
rpm=$rspDir/docker/package/rstudio-server-rhel-pro-99.9.9-x86_64-debug.rpm
while getopts 'r:s' arg; do
dockerFile=Dockerfile.rsp-session-local-build
imageTag=rstudio:session-local-build

while getopts 'd:i:r:s' arg; do
  case $arg in
    d) dockerFile=$OPTARG ;;
    i) imageTag=$OPTARG ;;
    r) rpm=$OPTARG ;;
    s) skipCompile=true ;;
    *) error "Unexpected option $arg" ;;
  esac
done

rpmName=$(basename $rpm)
rpmDir=$(dirname $rpm)

# build RPM by running docker-compile
if [ $skipCompile = false ]; then
   cd $rspDir/docker
   export CMAKE_BUILD_TYPE="Debug"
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
sudo chown `whoami` $rpmDir
minikube mount $rpmDir:/docker/build &
sleep 5

# build the image
echo "Building docker image with package /docker/build/$rpmName"
echo "cd /docker && docker build -t $imageTag -f ./$dockerFile " \
      "--build-arg RSP_PACKAGE_PATH=build/$rpmName . ; exit" | minikube ssh

# cancel the minikube mounts
kill %1
kill %2
