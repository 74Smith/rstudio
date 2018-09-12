#!/bin/bash

installKubectl() 
{
   curl -LO https://storage.googleapis.com/kubernetes-release/release/$(curl -s https://storage.googleapis.com/kubernetes-release/release/stable.txt)/bin/linux/amd64/kubectl && \
   chmod +x ./kubectl && \
   sudo mv ./kubectl /usr/local/bin/kubectl
}

installMinikube()
{
   curl -Lo minikube https://storage.googleapis.com/minikube/releases/v0.25.2/minikube-linux-amd64 && \
   chmod +x minikube && \
   sudo mv minikube /usr/local/bin/
}

force=false
while getopts 'f' flag; do
  case "${flag}" in
    f) force=true ;;
    *) error "Unexpected option ${flag}" ;;
  esac
done

# check to see if minikube/kubectl are installed and install them if not
if hash kubectl 2>/dev/null &&  [ $force = false ]; then
   echo "kubectl already installed"
else
   echo "Installing kubectl..."
   if installKubectl; then
      echo "kubectl successfully installed"
   else
      echo "Failed to install kubectl"
      exit 1
   fi
fi

if hash minikube 2>/dev/null && [ $force = false ]; then
   echo "minikube already installed"
else
   echo "Installing minikube..."
   if installMinikube; then
      echo "minikube successfully installed"
   else
      echo "Failed to install minikube"
      exit 1
   fi
fi

# ensure token file exists to provision kubernetes users
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOKEN_FILE_NAME="kubernetes_tokens.csv"
LOCAL_TOKEN_FILE="$SCRIPT_DIR/$TOKEN_FILE_NAME"
VM_TOKEN_FILE="/hosthome/$(whoami)/kubernetes_tokens.csv"

if [ ! -f $LOCAL_TOKEN_FILE ]; then
   echo "Token file does not exist: $LOCAL_TOKEN_FILE"
   exit 1
fi

# copy token file to home directory as minikube only mounts the home dirs into its VM
cp $LOCAL_TOKEN_FILE ~/

# copy the metrics-server addons folder to minikube
cp -Rp metrics-server ~/.minikube/addons/

# start minikube
minikube start --disk-size 40g --extra-config=apiserver.Authorization.Mode=RBAC --extra-config=apiserver.Authentication.TokenFile.TokenFile="$VM_TOKEN_FILE" --extra-config=apiserver.EnableAggregatorRouting=true

echo "Started minikube with token file: $LOCAL_TOKEN_FILE"

# mount docker subdir into the minikube VM
echo "Mounting minikube directories..."
minikube mount $(readlink -e $(pwd)/../docker):/docker &
sleep 5

# build docker images
#echo "Building docker images..."
#echo "cd /docker && /docker/build-images.sh && exit" | minikube ssh

echo "Creating service account and permissions..."
# create service account with necessary impersonation permissions
kubectl create namespace rstudio

kubectl create serviceaccount job-launcher --namespace rstudio

kubectl create clusterrole job-launcher-api \
   --verb=impersonate \
   --resource=users,groups,serviceaccounts

kubectl create rolebinding job-launcher-impersonation \
   --clusterrole=job-launcher-api \
   --group=system:serviceaccounts:rstudio \
   --namespace=rstudio

kubectl create rolebinding job-launcher-admin \
   --clusterrole=cluster-admin \
   --group=system:serviceaccounts:rstudio \
   --namespace=rstudio

# create rstudio-users role
kubectl create role rstudio-users \
   --verb=get,list,watch,create \
   --resource=jobs,jobs/status \
   --namespace=rstudio

kubectl create role rstudio-users-pods \
   --verb=get,list \
   --resource=pods,pods/log \
   --namespace=rstudio

kubectl create rolebinding rstudio-user \
   --role=rstudio-users \
   --group=rstudio-users \
   --namespace=rstudio

kubectl create rolebinding rstudio-user-pods \
   --role=rstudio-users-pods \
   --group=rstudio-users \
   --namespace=rstudio 

kubectl create rolebinding rstudio-api-user \
   --role=view \
   --group=rstudio-users

# set up necessary permissions to run the kubernetes dashboard
kubectl create clusterrolebinding kube-system \
   --clusterrole=cluster-admin \
   --group=system:serviceaccounts:kube-system \
   --namespace=kube-system

# get the auth token for the service account
KUBERNETES_AUTH_SECRET=$(kubectl get serviceaccount job-launcher --namespace=rstudio -o jsonpath='{.secrets[0].name}')
export KUBERNETES_AUTH_TOKEN=$(kubectl get secret $KUBERNETES_AUTH_SECRET --namespace=rstudio -o jsonpath='{.data.token}' \
                               | base64 -d)

echo "Add the following to /etc/rstudio/launcher.kubernetes.conf:"
echo "---"
echo "auth-token=$KUBERNETES_AUTH_TOKEN"
echo "api-url=https://$(minikube ip):8443"

kill %1
