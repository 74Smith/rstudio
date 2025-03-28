#!/bin/bash

echo "Building workbench api doc in: $(pwd)"

(cd api-doc; python3 genApiDoc.py > ../interface_api.gen.qmd)

if [ "$?" == "0" ] ; then
   echo "Successfully built: $(ls -l interface_api.gen.qmd)"
else
   echo "Failed to build workbench-api doc file in $(pwd) with contents: $(ls -l)"
   exit 1
fi
