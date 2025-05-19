#!/bin/bash
arch=$(arch)
if [[ $arch == "amd64" ]]; then
  arch="x86_64"
elif [[ $arch == "aarch64" ]]; then
  arch="arm64"
else
  echo "Unsupported architecture: $arch"
  exit 1
fi
filter=".session.platforms.\"multi-$arch\".link"
if [[ $BRANCH_NAME == "latest" ]]; then
  filter=".products$filter"
fi
components_link=$(curl https://dailies.rstudio.com/rstudio/$BRANCH_NAME/index.json | jq -r $filter)

mkdir -p /usr/lib/rstudio-server

curl -o /tmp/rstudio-server.tar.gz $components_link
tar -xzf /tmp/rstudio-server.tar.gz --strip-components=1 -C /usr/lib/rstudio-server

rm /tmp/rstudio-server.tar.gz
