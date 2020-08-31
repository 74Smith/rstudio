#!/bin/bash

# determine branch (default to master)
BRANCH=master
if [ "$1" != "" ]
then
  BRANCH=$1
fi

unameOut="$(uname -s)"
case "${unameOut}" in
    Darwin*)    isMacOs=true;;
    *)          isMacOs=false;;
esac

calculatePath() {
   if [ "$isMacOs" = true ] ; then
      if hash grealpath &> /dev/null; then
         eval "$2=$(grealpath $1)"
      else
         echo "This script requires Homebrew's coreutils. After installing homebrew, run \"brew install coreutils\", then try this script again."
         exit 1
      fi
   else
      eval "$2=$(readlink -e $1)"
   fi    
}

# path to this script
scriptPath="$(readlink -f $(dirname ${BASH_SOURCE[0]}))"

# path to pro repo
# calculated by working backwards from this script's path
proPath=""
calculatePath "$scriptPath/.." proPath

# path to rstudio repo (assumed by default to be in the same directory as rstudio-pro)
# calculated by working backwards from this script's path
rstudioPath=""
calculatePath "$scriptPath/../../rstudio" rstudioPath

while getopts 'p:' arg; do
  case $arg in
    p) rstudioPath=$OPTARG ;;
    *) error "Unexpected option $arg" ;;
  esac
done

# ensure open-source repo is on latest
cd "$rstudioPath"
git checkout $BRANCH
git pull

cd "$proPath"

# get the files that were modified in the pro repo
output=$(git diff --name-only --diff-filter=M --cached origin/$BRANCH)
read -r -d ' ' -a changedFiles <<< "$output"

# get the files that were removed in the pro repo
output=$(git diff --name-only --diff-filter=D --cached origin/$BRANCH)
read -r -d ' ' -a removedFiles <<< "$output"

# get the list of brand new files added to the pro repo
output=$(git diff --name-only --diff-filter=A --cached origin/$BRANCH)
read -r -d ' ' -a newFiles <<< "$output"

# merge over any modified files that already exist in the open source repo
# if they do not exist, that means that they do not belong in open source
# so we simply skip over them
for i in "${changedFiles[@]}"
do
   echo "Testing $rstudioPath/$i"
   if [ -f "$rstudioPath/$i" ]; then
      cd "$proPath"
      echo "Merging changes to $i..."
      git diff origin/$BRANCH $i > patch.tmp
      cd "$rstudioPath"
      git apply --whitespace=fix --reject "$proPath/patch.tmp"
      echo "Successfully merged changes to $i"
   else
      echo "Modified file $i does not exist in open source repo - skipping..."
   fi  
done

# remove temporary patch file if we created one
rm -f "$proPath/patch.tmp"

# remove any files that were removed from the pro repo if they exist in open source
for i in "${removedFiles[@]}"
do
   if [ -f "$rstudioPath/$i" ]; then
      echo "Removing file $i"
      cd "$rstudioPath"
      git rm "$i"
      cd "$proPath"
   else
      echo "Removed file $i does not exist in open source repo - skipping..."
   fi  
done

# add any new files from the pro repo if prompted to
for i in "${newFiles[@]}"
do
   read -p "Add file $i to open source repo (y/n)?" choice
   case "$choice" in 
      y|Y ) cp "$proPath/$i" "$rstudioPath/$i" ;;
      n|N ) continue ;;
      * ) continue ;;
   esac
done
