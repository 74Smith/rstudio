#! /bin/bash
set -e

# clone the swagger2markup utility
git clone https://github.com/Swagger2Markup/swagger2markup-cli.git
cd swagger2markup-cli

# ensure that we use v1.3.3
git checkout v1.3.3

# build the utility
gradle assemble

# convert swagger doc to markup
java -jar ./build/libs/swagger2markup-cli-1.3.3.jar convert -i ../../../swagger/swagger.yaml --outputFile ../swagger-docs

# convert swagger markup to static HTML
cd ..
asciidoctor *.adoc
