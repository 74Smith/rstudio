#!/bin/bash

sudo cp -Rp ../rsp-jupyter /usr/local/lib/python2.7/dist-packages/jupyter_contrib_nbextensions/nbextensions/
sudo jupyter contrib nbextensions install
