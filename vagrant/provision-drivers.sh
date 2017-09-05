
# install unixodbc (prereq for odbc package)
sudo apt-get install -y unixodbc-dev

# install drivers
wget -O - https://s3-us-west-2.amazonaws.com/rstudio-odbc/7C152C12/odbc-install.sh | sudo bash -s -- --eula --verbose

