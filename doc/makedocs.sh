#!/bin/bash

set -e

pandoc --toc --chapters --number-sections \
       --include-in-header=header.tex \
       --include-before-body=cover.tex \
       --template=template.tex \
       --highlight-style=tango \
       --variable documentclass="book" \
       --variable classoption="oneside" \
       --variable geometry:margin=1.25in \
       --variable fontsize=12pt \
       toc.md ssl.md google_accounts.md \
       -o docs.pdf