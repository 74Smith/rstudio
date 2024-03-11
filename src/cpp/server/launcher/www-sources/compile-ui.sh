#!/usr/bin/env bash

# compile launcher UI
npx tsc --outFile ../www-launcher/js/launcher.js

printf "\n\033[33mDid you remember to copy any changes from ../www-launcher/js to the vs-code extension repo?\033[0m\n\n"
