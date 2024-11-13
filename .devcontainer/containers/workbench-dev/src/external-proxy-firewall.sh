#!/bin/bash

# This is a helper script to set up a "firewall" in a docker container to only allow incoming connections
# through an external proxy docker container. Must be run during the docker container startup

if [ -z "$HTTP_PROXY" ]; then
    echo "HTTP_PROXY environment variable is not set. Exiting..."
    exit 0
fi

echo "Setting up firewall to only allow incoming connections through external proxy"

# Check if iptables is installed
if ! command -v iptables &> /dev/null
then
    # Install iptables
    sudo apt-get update && sudo apt-get install -y iptables
fi

EXTERNAL_PROXY_DNS="external-proxy-${OS_ARCH}"

sudo iptables -I INPUT -p tcp -m conntrack --ctstate ESTABLISHED,RELATED --ctorigdstport 80  -j REJECT
sudo iptables -I INPUT -p tcp -m conntrack --ctstate ESTABLISHED,RELATED --ctorigdstport 443  -j REJECT
sudo iptables -I INPUT -p tcp -m conntrack --ctstate ESTABLISHED,RELATED --ctorigdstport 80 -s host.docker.internal -j ACCEPT
sudo iptables -I INPUT -p tcp -m conntrack --ctstate ESTABLISHED,RELATED --ctorigdstport 443 -s host.docker.internal -j ACCEPT
sudo iptables -I INPUT -p tcp -m conntrack --ctstate ESTABLISHED,RELATED --ctorigdstport 443 -s external_proxy-${OS_ARCH} -j ACCEPT
sudo iptables -I INPUT -p tcp -m conntrack --ctstate ESTABLISHED,RELATED --ctorigdstport 80 -s external_proxy-${OS_ARCH}  -j ACCEPT
