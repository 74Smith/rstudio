#!/bin/bash
set -e


DISTRO=$1
if [[ -z $DISTRO ]]; then
  echo "Usage: $0 <distro>"
  exit 1
fi

DESTDIR=`dirname $(realpath $0)`

if [ -z "$RSTUDIO_VERSION_MAJOR" ]; then
  RSTUDIO_VERSION_MAJOR=$(cut -d . -f 1 $DESTDIR/../../../version/CALENDAR_VERSION)
  RSTUDIO_VERSION_MINOR=$(cut -d . -f 2 $DESTDIR/../../../version/CALENDAR_VERSION)
  RSTUDIO_VERSION_PATCH=$(cat $DESTDIR/../../../version/PATCH)
fi

if [[ "$DISTRO" == "redhat" ]]; then
  if [[ -d rpmbuild/BUILD/selinux-policy-* ]]; then
    rm -rf rpmbuild/BUILD/selinux-policy-*
  fi
  echo "Downloading source policy..."
  dnf download --source selinux-policy-targeted
  echo "Extracting source policy..."
  rpmbuild -rc --nodeps --define "_topdir $DESTDIR/rpmbuild" selinux-policy-*.src.rpm
  cd $(ls -d rpmbuild/BUILD/selinux-policy-*/ | grep -v -- '-contrib-')
elif [[ "$DISTRO" == "debian" ]]; then
  echo "Extracting source policy..."
  if [[ -d selinux-policy-src ]]; then
    rm -rf selinux-policy-src
  fi
  tar xf /usr/src/selinux-policy-src.tar.*
  cd selinux-policy-src
  # Work around a bug in Jammy's standard policy
  sed -i 's/brctl = module/brctl = off/' policy/modules.conf
else
  echo "Unsupported distro type: $DISTRO"
  exit 1
fi

MAKE="make DISTRO=$DISTRO TYPE=mcs UNK_PERMS=allow UBAC=n DIRECT_INITRC=n MONOLITHIC=n MLS_CATS=1024 MCS_CATS=1024 DESTDIR=$DESTDIR"

# Detect which interfaces are available in the policy tree, generating workbench.te from workbench.te.in
PYTHON3=$(which python3 2> /dev/null || true)
$PYTHON3 $DESTDIR/detect_interfaces.py $(pwd)

# Copy the source files into the policy tree
mkdir -p policy/modules/workbench
cp $DESTDIR/workbench.te $DESTDIR/workbench.if $DESTDIR/workbench.fc $DESTDIR/metadata.xml policy/modules/workbench/
echo "workbench = module" >> policy/modules.conf

echo "Building policy tree..."

if grep -q 'CODENAME=focal' /etc/os-release; then
  # Work around bugs in Focal's standard policy
  patch -u -p0 -i $DESTDIR/selinux-focal.patch
fi
if [[ -f support/gentemplates.sh ]]; then
  chmod 0777 support/gentemplates.sh
fi

$MAKE validate
cp workbench.pp $DESTDIR

echo "Building documentation tools..."
mkdir -p contexts
if [[ -f ./support/fc_sort.py ]]; then
  chmod 0777 ./support/fc_sort.py
  touch contexts/file_contexts
  cat tmp/*.mod.fc | ./support/fc_sort.py /dev/stdin contexts/file_contexts
else
  $MAKE support/fc_sort
  cat tmp/*.mod.fc | ./support/fc_sort /dev/stdin contexts/file_contexts
fi
touch contexts/file_contexts.homedirs
touch contexts/file_contexts.local
cp -r /etc/selinux/*/contexts/* contexts/ || true

$MAKE doc/policy.xml
cp doc/policy.xml contexts/policy.xml

if grep 'layerxml):' Makefile | grep -q doctmpdir; then
  $MAKE doc/tmp/workbench.xml
  cp doc/tmp/workbench.xml $DESTDIR
else
  $MAKE tmp/workbench.xml
  cp tmp/workbench.xml $DESTDIR
fi

echo "Building documentation..."
sepolicy -P tmp/policy.bin manpage -p $DESTDIR -r ./contexts/ --source_files -d workbench_t workbench_server_t workbench_worker_t
echo sepolicy -P tmp/policy.bin manpage -p $DESTDIR -r ./contexts/ --source_files -d workbench_t workbench_server_t workbench_worker_t

echo "Done."
