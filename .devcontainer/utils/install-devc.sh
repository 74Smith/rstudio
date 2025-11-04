#!/bin/bash
if [[ "$1" == "--help" ]] || [[ "$1" == "-h" ]]; then
  echo "Usage: $0 [path]"
  echo ""
  echo "Installs devc and devcsh into the specified path."
  echo ""
  echo "If path is not specified, a default is chosen:"
  echo "    - If ~/.local/bin exists, use ~/.local/bin"
  echo "    - If ~/bin exists, use ~/bin"
  echo "    - If ~/.local exists, create ~/.local/bin and use it"
  echo "    - Otherwise create ~/bin and use it"
  echo ""
  echo "The installation path should ideally be in your PATH."
  exit 0
fi

if [ -n "$1" ]; then
  TARGET="$1"
elif [ -d ~/.local/bin ]; then
  TARGET=$(realpath ~/.local/bin)
elif [ -d ~/bin ]; then
  TARGET=$(realpath ~/bin)
elif [ -d ~/.local ]; then
  TARGET=$(realpath ~/.local/bin)
else
  TARGET=$(realpath ~/bin)
fi

cd $(dirname $0)
mkdir -p $TARGET
rm -f $TARGET/devc $TARGET/devcsh 2> /dev/null
cp $(realpath ./devc.sh) $TARGET/devc
ln -s $TARGET/devc $TARGET/devcsh

echo "devc and devcsh installed to $TARGET"
if ! [[ ":$PATH:" = *":$TARGET:"* ]]; then
  echo ""
  echo "NOTE: This directory is not on your PATH."
  echo "You may need to use a full path to invoke devc."
fi

if ! which jq > /dev/null; then
  echo ""
  echo "WARNING: The 'jq' command could not be found."
fi

if ! which ip > /dev/null; then
  echo ""
  echo "WARNING: The 'ip' command could not be found."
fi
