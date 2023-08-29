#!/usr/bin/env bash
#
# insert_nss_entry.sh
#
# Copyright (C) 2023 by Posit Software, PBC
#
# Unless you have received this program directly from Posit Software pursuant
# to the terms of a commercial license agreement with Posit Software, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#
#

set -e

# Check to make sure /etc/nsswitch.conf exists
if [ ! -f /etc/nsswitch.conf ]; then
   echo "ERROR: /etc/nsswitch.conf does not exist"
   exit 1
fi

# Check to see if pwb exists in /etc/nsswitch.conf already
if grep -q "pwb" /etc/nsswitch.conf; then
   echo "pwb already exists in /etc/nsswitch.conf"
   exit 0
fi

# insert pwb into /etc/nsswitch.conf
# See: https://git.launchpad.net/ubuntu/+source/sssd/tree/debian/libnss-sss.postinst?id=4fa1de848080c10b7d43caebbc4b6d33a52877d6
echo "Inserting /etc/nsswitch entry for pwb."
sed -i --regexp-extended '/^(passwd|group|shadow):/ { /\bpwb\b/! s/$/ pwb/ }' /etc/nsswitch.conf
