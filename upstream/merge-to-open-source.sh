#/bin/bash
set -e

# path to this script
scriptPath="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"

# path to pro repo
# calculated by working backwards from this script's path
proPath=$(readlink -f "$scriptPath/..")

# path to rstudio repo (assumed by default to be in the same directory as rstudio-pro)
# calculated by working backwards from this script's path
rstudioPath=$(readlink -e "$scriptPath/../../rstudio")

while getopts 'p:' arg; do
  case $arg in
    p) rstudioPath=$OPTARG ;;
    *) error "Unexpected option $arg" ;;
  esac
done

# ensure open-source repo is on latest master
cd "$rstudioPath"
git checkout master
git pull

# get the list of files changed in the pro repo
cd "$proPath"
diff=$(git diff --stat)

# get the files that were modified in the pro repo
output=$(git diff --name-only --diff-filter=M --cached origin/master)
changedFiles=($output)

# get the files that were removed in the pro repo
output=$(git diff --name-only --diff-filter=D --cached origin/master)
removedFiles=($output)

# get the list of brand new files added to the pro repo
output=$(git diff --name-only --diff-filter=A --cached origin/master)
newFiles=($output)

# merge over any modified files that already exist in the open source repo
# if they do not exist, that means that they do not belong in open source
# so we simply skip over them
for i in "${changedFiles[@]}"
do
   if [ -f "$rstudioPath/$i" ]; then
      cd "$proPath"
      echo "Merging changes to $i..."
      git diff origin/master $i > patch.tmp
      cd "$rstudioPath"
      git apply "$proPath/patch.tmp"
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
