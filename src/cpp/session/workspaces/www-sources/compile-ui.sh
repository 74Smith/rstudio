#!/usr/bin/env bash

set -e

echo "=== Cleaning out existing build/ folder ==="
rm -rf build/

echo "=== Building React sources with NPM ==="
npm run build

echo "=== Copying assets ==="

# clean out existing JavaScript and copy new
rm -f ../www-workspaces/static/js/main.*.js
cp build/static/js/main.*.js ../www-workspaces/static/js/

# clean out existing CSS and copy new
rm -f ../www-workspaces/static/css/main.*.css
cp build/static/css/main.*.css ../www-workspaces/static/css/

# clean out existing compiled media and copy new
rm -f ../www-workspaces/static/media/*
cp build/static/media/* ../www-workspaces/static/media/

# copy root HTML
cp build/index.html ../www-workspaces/index.htm

echo "=== Compilation complete ==="
