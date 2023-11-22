# Posit Workbench Performance Metrics Using Prometheus + Grafana 

## Introduction

This describes how to enable the prometheus/grafana integration for performance metrics. The example dashboard reports usage and performance metrics to make it easier to understand system usage, and performance.

## Install Prometheus

Run these commands to install prometheus:
```
VERSION=2.39.1
NAME="${VERSION}.linux"
cd /tmp
wget https://github.com/prometheus/prometheus/releases/download/v${VERSION}/prometheus-${NAME}-amd64.tar.gz
tar xvfz prometheus-${NAME}-amd64.tar.gz
rm prometheus-${NAME}-amd64.tar.gz
sudo mv prometheus-${NAME}-amd64 /opt/prometheus

sudo useradd --no-create-home --shell /bin/false prometheus 

sudo tee -a /etc/systemd/system/prometheus.service << EOF
[Unit]
Description=Prometheus Server
Documentation=https://prometheus.io/docs/introduction/overview/
After=network-online.target

[Service]
User=prometheus
Restart=on-failure
RestartSec=5
TimeoutStopSec=300
WorkingDirectory=/opt/prometheus
EnvironmentFile=/etc/default/prometheus
ExecStart=/opt/prometheus/prometheus \$OPTIONS
ExecReload=/bin/kill -HUP \$MAINPID

[Install]
WantedBy=multi-user.target
EOF

sudo mkdir /opt/prometheus/data
sudo chown -R prometheus:prometheus /opt/prometheus
sudo systemctl daemon-reload
sudo systemctl enable prometheus
sudo systemctl start prometheus
```

## Configure Prometheus to scrape Posit Workbench

```
sudo tee -a /etc/default/prometheus << EOF
OPTIONS='--config.file=/etc/prometheus/prometheus.yml --web.enable-admin-api --web.external-url=/prometheus/ --web.route-prefix=/'
EOF
sudo chown prometheus:prometheus /etc/default/prometheus

sudo mkdir /etc/prometheus
sudo tee -a /etc/prometheus/prometheus.yml << EOF
global:
  scrape_interval: 15s

scrape_configs:
- job_name: rserver
  static_configs:
          - targets: ['localhost:8787']

EOF
sudo chown -R prometheus:prometheus /etc/prometheus
```



Note: if you are also installing the system-level metrics, [node_exporter](https://prometheus.io/docs/guides/node-exporter/), the scrape_configs above look like:
```
scrape_configs:
- job_name: node
  static_configs:
          - targets: ['localhost:9100']
- job_name: rserver
  scheme: http
  static_configs:
          - targets: ['localhost:8787']
```

If using SSL change the scheme to https and localhost:8787 to the ip-address of the server on the default port (:443 )

Confirm that the targets are working in the prometheus dashboard: http://<host>:9090/graph

## Install Grafana

Follow the instructions for installing grafana:

https://grafana.com/docs/grafana/latest/setup-grafana/installation/

Quickstart for ubuntu/debian:

```
VERSION="9.2.2"
cd /tmp
sudo apt-get install -y libfontconfig1
wget https://dl.grafana.com/oss/release/grafana_${VERSION}_amd64.deb
sudo dpkg -i grafana_${VERSION}_amd64.deb

sudo systemctl daemon-reload
sudo systemctl start grafana-server
sudo systemctl status grafana-server.service
```

Navigate to the grafana dashboard at: http://<host>:3000/

Login as admin/admin then change the admin password.

## Add Prometheus Data Source

Add a prometheus data source pointing to the prometheus instance above. It's port is usually 9090 so set the host to localhost:9090.

## Import the Dashboard

Import the dashboard `/usr/lib/rstudio-server/extras/grafana/workbench-dashboard.json`
