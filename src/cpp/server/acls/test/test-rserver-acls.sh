#!/bin/bash

rm -f /var/log/rstudio/rstudio-server/rserver-acls.log

if [ "$USER" != "root" ] ; then
   echo "This test script must run as root to launch rserver-acls properly"
   exit 1
fi	

BASE=/tmp/test-acls
# For NFS4 environment, run a load balanced env with nfs4 and use this dir
#BASE=/mnt/home/jeff/test-acls
mkdir -p $BASE
chmod 777 $BASE

USR1=jvroom
USR1_UID=$(id -u $USR1)
USR2=jjv
USR2_UID=$(id -u $USR2)
USR3=muser1
USR3_UID=$(id -u $USR3)


# Only needed if using using nfs4 and principal_type username
NFS4DOMAIN=us-west-2.compute.internal
PRINCIPAL_TYPE=uid

# group all users are in
#SHARED_GROUP=rstudio-users
SHARED_GROUP=docker
# group only USR1 is in
UNSHARED_GROUP=$USR1

if command -v nfs4_getfacl &> /dev/null; then
   NFSVERS=nfsv4
   NFSDOMAIN=$NFS4DOMAIN
else
   NFSVERS=nfsv3
   NFSDOMAIN=
   PRINCIPAL_TYPE=username
fi

# modes for perms on the root dir
DIR_MODE=4

while getopts ':d:34' opt; do
  case "$opt" in
    d)
      DIR_MODE=$OPTARG
      ;;

    3)
      NFSVERS=nfsv3
      NFSDOMAIN=
      ;;

    4)
      NFSVERS=nfsv4
      NFSDOMAIN=$NFS4DOMAIN
      ;;

    :)
      echo -e "option requires an argument.\nUsage: $(basename $0) [-3] [-4] [-d 1-4]"
      exit 1
      ;;

    ?)
      echo -e "Invalid command option.\nUsage: $(basename $0) [-3] [-4] [-d 1-4]"
      exit 1
      ;;
  esac
done
shift "$(($OPTIND -1))"

echo "Running tests with DIR_MODE=${DIR_MODE} and ${NFSVERS}"

rm -rf $BASE
mkdir $BASE

# No group or other perms - root must get --x acls for access
if [ "$DIR_MODE" == "1" ] ; then
   chmod 700 $BASE
# Root has group perms for shared group - no --x acls needed for members
elif [ "$DIR_MODE" == "2" ] ; then
   chmod 770 $BASE
   chgrp ${SHARED_GROUP} $BASE
# Root has group perms but users are not in the group - --x acls needed
elif [ "$DIR_MODE" == "3" ] ; then
   chmod 770 $BASE
   chgrp ${UNSHARED_GROUP} $BASE
# Root has other perms - --x acls needed
elif [ "$DIR_MODE" == "4" ] ; then
   chmod 771 $BASE
   chgrp ${UNSHARED_GROUP} $BASE
# Group has --- perms, causing conflict when acls add to lstat's group perms
# that include acl x perms
elif [ "$DIR_MODE" == "5" ] ; then
   chmod 700 $BASE
   chgrp ${SHARED_GROUP} $BASE
# Root has other perms - --x acls needed 
else
   chmod 755 $BASE
fi   

printAcls()
{
   echo "Acls for: $1" 
   if [ "$NFSVERS" == "nfsv4" ] ; then
      nfs4_getfacl $1	    
   else    
      getfacl $1	    
   fi    
   ls -ld $1
}

newDir()
{
   rm -rf $1
   mkdir $1
   chmod 700 $1
   chown $2 $1
}

new777Dir()
{
   rm -rf $1
   mkdir $1
   chmod 777 $1
   chown $2 $1
}

new711Dir()
{
   rm -rf $1
   mkdir $1
   chmod 711 $1
   chown $2 $1
}

newProjDir()
{
   newDir $1 $2
   touch $1/test-file
   chown $2 $1/test-file
   chmod 600 $1/test-file

   echo "Original project directory permissions"
   printAcls $1
}

newUploadFile()
{
   local upload_tmp=/tmp/$2
   local upload_file_path=$1/$2
   touch ${upload_tmp}
   chown $3 ${upload_tmp}
   chmod 600 ${upload_tmp}
   mv ${upload_tmp} ${upload_file_path}
   echo "New uploaded file acls:"
   printAcls $1
}

addAclsForUser()
{
   usr_uid=$1
   proj_dir=$2
   proj_users="\"$3\""
   if [ "$4" != "" ] ; then
     proj_users="${proj_users},\"$4\""
   fi
   echo "Using $proj_users"

   /usr/lib/rstudio-server/bin/rserver-acls $usr_uid $BASE << EOF
{"version":"${NFSVERS}","principal_type":"${PRINCIPAL_TYPE}","domain":"${NFSDOMAIN}","operation":"apply_acl","request_uid":${usr_uid},"uids":[${usr_uid}],"objects":[{"object_type":"object_type_project","object_path":"${proj_dir}"},{"object_type":"object_type_file","object_path":"${proj_dir}/test-file"}],"usernames":[${proj_users}]}
EOF
}

removeAcls()
{
   usr_uid=$1 
   proj_dir=$2
   /usr/lib/rstudio-server/bin/rserver-acls $usr_uid $BASE << EOF
{"version":"${NFSVERS}","principal_type":"${PRINCIPAL_TYPE}","domain":"${NFSDOMAIN}","operation":"apply_acl","request_uid":${usr_uid},"uids":[${usr_uid}],"objects":[{"object_type":"object_type_project","object_path":"${proj_dir}"},{"object_type":"object_type_file","object_path":"${proj_dir}/test-file"}],"usernames":[]}
EOF
}

resetAcls()
{
   usr_uid=$1
   reset_path=$2
   /usr/lib/rstudio-server/bin/rserver-acls $usr_uid << EOF
{"version":"${NFSVERS}","principal_type":"${PRINCIPAL_TYPE}","domain":"${NFSDOMAIN}","operation":"reset_mask","request_uid":${usr_uid},"objects":[{"object_type":"object_type_file","object_path":"${reset_path}"}]}
EOF
}

reportError()
{
   echo "----- TEST FAILED: $testName with DIR_MODE: $DIR_MODE -----: "	 
   echo $1 
   exit -1
}

testDirAclsForUser()
{
   local proj_dir=$1
   local usr=$2
   if sudo -u $usr bash -c 'cd ${proj_dir}'; then
      echo "Successfully accessed ${proj_dir} as $usr"
   else
      reportError "Error unable to accessed ${proj_dir} as $usr"
   fi
}

testProjAclsForUser()
{
   testDirAclsForUser $1 $2
   local proj_dir=$1
   local usr=$2
   if sudo -u $usr ls ${proj_dir} >& /dev/null; then
      echo "Successful list of ${proj_dir} as $usr"
   else
      reportError "Error unable to list ${proj_dir} as $usr"
   fi
   if sudo -u $usr cat ${proj_dir}/test-file ; then
      echo "File ${proj_dir}/test-file properly readable for user: $usr"
   else
      reportError "Error: ${proj_dir}/test-file is not readable for user: $usr"
   fi
}

testNoProjAclsForUser()
{
   local proj_dir=$1
   local usr=$2
   if sudo -u $usr ls ${proj_dir} >& /dev/null; then
      reportError "Error able to list ${proj_dir} from prohibited user $usr "
   else
      echo "Successfully unable to list ${proj_dir} as prohibited user $usr"
   fi
   if sudo -u $usr cat ${proj_dir}/test-file ; then
      reportError "Error: ${proj_dir} is readable for prohibited user: $usr"
   else
      echo "Successfully unable to read project file in ${proj_dir} for prohibited user: $usr"
   fi
}

testProjFileAclsForUser()
{
   local proj_dir=$1
   local proj_file=$2
   local usr=$3
   testDirAclsForUser $1 $3
   if sudo -u $usr ls ${proj_dir} >& /dev/null; then
      echo "Successful list of ${proj_dir} as $usr"
   else
      reportError "Error unable to list ${proj_dir} as $usr"
   fi
   if sudo -u $usr cat ${proj_dir}/${proj_file} ; then
      echo "File ${proj_dir}/${proj_file} is properly readable for user: $usr"
   else
      reportError "Error: ${proj_dir}/${proj_file} is not readable for user: $usr"
   fi
}

test1()
{
   testName="test1"
   local proj_dir=${BASE}/${USR1}-dir1
   newProjDir ${proj_dir} $USR1

   addAclsForUser ${USR1_UID} $proj_dir $USR2

   printAcls $proj_dir
   printAcls $BASE

   testProjAclsForUser $proj_dir $USR1
   testProjAclsForUser $proj_dir $USR2
   testNoProjAclsForUser $proj_dir $USR3
}

# test with a parent project directory adding and removing acls
test2()
{
   testName="test2"
   local parent_dir="${BASE}/${USR1}-parent1"
   newDir ${parent_dir} $USR1

   local proj_dir="${BASE}/${USR1}-parent1/sub-dir1"
   newProjDir ${proj_dir} $USR1

   addAclsForUser ${USR1_UID} $proj_dir $USR2

   #printAcls $proj_dir
   #printAcls $BASE

   testProjAclsForUser $proj_dir $USR1
   testProjAclsForUser $proj_dir $USR2
   testNoProjAclsForUser $proj_dir $USR3

   testDirAclsForUser $parent_dir $USR1
   testDirAclsForUser $parent_dir $USR2

   echo "--- Successfully added acls for $USR2 to $proj_dir ---"

   removeAcls ${USR1_UID} $proj_dir
   #printAcls $proj_dir
   #printAcls $BASE

   echo "Removed acls"

   testProjAclsForUser $proj_dir $USR1

   echo "test proj acls"
   testNoProjAclsForUser $proj_dir $USR2
   testNoProjAclsForUser $proj_dir $USR3

   echo "--- Successfully removed acls for $USR2 to $proj_dir ---"
}

# Test for issue #5309
# test with a parent700(rwx------)/subdir(rwxrwxrwx)/ project directory adding and removing acls
test3()
{
   testName="test3"
   local parent_dir="${BASE}/${USR1}-parent700"
   newDir ${parent_dir} $USR1

   local sub_dir="${BASE}/${USR1}-parent700/subdir777"
   new777Dir ${sub_dir} $USR1

   local proj_dir="${BASE}/${USR1}-parent700/subdir777/proj"
   newProjDir ${proj_dir} $USR1

   addAclsForUser ${USR1_UID} $proj_dir $USR2

   printAcls $parent_dir

   testProjAclsForUser $proj_dir $USR1
   testProjAclsForUser $proj_dir $USR2
   testNoProjAclsForUser $proj_dir $USR3

   testDirAclsForUser $parent_dir $USR1
   testDirAclsForUser $parent_dir $USR2

   echo "--- Successfully added acls for $USR2 to $proj_dir ---"

   removeAcls ${USR1_UID} $proj_dir
   #printAcls $proj_dir
   #printAcls $BASE

   echo "Removed acls"

   testProjAclsForUser $proj_dir $USR1

   echo "test proj acls"
   testNoProjAclsForUser $proj_dir $USR2
   testNoProjAclsForUser $proj_dir $USR3

   echo "--- Successfully removed acls for $USR2 to $proj_dir ---"
}

# Test for issue #5309
# test with a parent711(rwx--x--x)/subdir711(rwx--x--x)/ project directory adding and removing acls
test4()
{
   testName="test4"
   local parent_dir="${BASE}/${USR1}-parent711"
   new711Dir ${parent_dir} $USR1

   local sub_dir="${BASE}/${USR1}-parent711/subdir711"
   new711Dir ${sub_dir} $USR1

   local proj_dir="${BASE}/${USR1}-parent711/subdir711/proj"
   newProjDir ${proj_dir} $USR1

   addAclsForUser ${USR1_UID} $proj_dir $USR2

   printAcls $parent_dir

   testProjAclsForUser $proj_dir $USR1
   testProjAclsForUser $proj_dir $USR2
   testNoProjAclsForUser $proj_dir $USR3

   testDirAclsForUser $parent_dir $USR1
   testDirAclsForUser $parent_dir $USR2

   echo "--- Successfully added acls for $USR2 to $proj_dir ---"

   removeAcls ${USR1_UID} $proj_dir
   #printAcls $proj_dir
   #printAcls $BASE

   echo "Removed acls"

   testProjAclsForUser $proj_dir $USR1

   echo "test proj acls"
   testNoProjAclsForUser $proj_dir $USR2
   testNoProjAclsForUser $proj_dir $USR3

   echo "--- Successfully removed acls for $USR2 to $proj_dir ---"
}

test5()
{
   testName="test5"
   local proj_dir=${BASE}/${USR1}-dir5
   local upload_file_name=test-upload-file
   local upload_file_path=${proj_dir}/test-upload-file
   newProjDir ${proj_dir} $USR1

   # user1 creates a project and shares it to user 2
   addAclsForUser ${USR1_UID} $proj_dir $USR2

   # user2 uploades a file and mv's it so it will not have acls at first
   newUploadFile ${proj_dir} ${upload_file_name}  $USR2

   # resetAcls should reset the acls
   resetAcls ${USR2_UID} ${upload_file_path}

   printAcls ${upload_file_path}
   printAcls ${proj_dir}

   testProjAclsForUser $proj_dir $USR1
   testProjAclsForUser $proj_dir $USR2
   testNoProjAclsForUser $proj_dir $USR3
   testProjFileAclsForUser $proj_dir test-upload-file $USR1
}

test6()
{
   testName="test6"
   local proj_dir=${BASE}/${USR1}-dir1
   newProjDir ${proj_dir} $USR1

   addAclsForUser ${USR1_UID} $proj_dir $USR2

   testProjAclsForUser $proj_dir $USR2
   testNoProjAclsForUser $proj_dir $USR3

   addAclsForUser ${USR1_UID} $proj_dir $USR3

   printAcls $proj_dir
   printAcls $BASE

   testProjAclsForUser $proj_dir $USR1
   testProjAclsForUser $proj_dir $USR3
   testNoProjAclsForUser $proj_dir $USR2
}

test7()
{
   testName="test7"
   local proj_dir=${BASE}/${USR1}-dir1
   newProjDir ${proj_dir} $USR1

   addAclsForUser ${USR1_UID} $proj_dir $USR2

   testProjAclsForUser $proj_dir $USR2
   testNoProjAclsForUser $proj_dir $USR3

   addAclsForUser ${USR1_UID} $proj_dir $USR2 $USR3

   printAcls $proj_dir
   printAcls $BASE

   testProjAclsForUser $proj_dir $USR1
   testProjAclsForUser $proj_dir $USR2
   testProjAclsForUser $proj_dir $USR3
}

invalid1()
{
   testName="invalid1"
   local invalid_dir=/tmp/acl-project-invalid1
   local invalid_file=/tmp/acl-project-invalid1/invalid-acl-file

   rm -f ${invalid_file}
   rm -rf ${invalid_dir}
   mkdir ${invalid_dir}
   touch ${invalid_file}
   chown root ${invalid_dir}
   chown root ${invalid_file}
   chmod 700 ${invalid_dir}
   chmod 600 ${invalid_file}
   echo "Running acl test: invalid1: Expect warnings about dir not being in project and two rserver-acls commands should fail"
   addAclsForUser ${USR1_UID} ${invalid_dir} $USR2 > /tmp/acls-test-invalid1-add
   if grep '"succeeded":false' /tmp/acls-test-invalid1-add ; then
      echo "Add acls on invalid directory properly failed";
   else
      reportError "Test invalid1 - add acls succeeded when it should have failed: $(cat /tmp/acls-test-invalid1-add)"
   fi

   resetAcls ${USR2_UID} ${invalid_file} > /tmp/acls-test-invalid1-reset
   if grep '"succeeded":false' /tmp/acls-test-invalid1-reset ; then
      echo "Reset acls on invalid directory properly failed";
   else
      reportError "Test invalid1 - reset acls succeeded when it should have failed: $(cat /tmp/acls-test-invalid1-reset)"
   fi
}

invalid2()
{
   testName="invalid2"
   local invalid_dir=/tmp/acl-project-invalid2
   local invalid_file=/tmp/acl-project-invalid2/invalid-acl-file

   rm -f ${invalid_file}
   rm -rf ${invalid_dir}
   mkdir ${invalid_dir}
   touch ${invalid_file}
   chown root ${invalid_dir}
   chmod 700 ${invalid_dir}
   chmod 600 ${invalid_file}
   chown $USR2 ${invalid_file}
   echo "Running acl test: invalid2: Expect warnings about dir not being in project"
   addAclsForUser ${USR1_UID} ${invalid_dir} $USR2 > /tmp/acls-test-invalid2-add
   if grep '"succeeded":false' /tmp/acls-test-invalid2-add ; then
      echo "Add acls on invalid directory properly failed";
   else
      reportError "Test invalid2 - add acls succeeded when it should have failed: $(cat /tmp/acls-test-invalid2-add)"
   fi

   resetAcls ${USR2_UID} ${invalid_file} > /tmp/acls-test-invalid2-reset
   if grep '"succeeded":false' /tmp/acls-test-invalid2-reset ; then
      echo "Reset acls on invalid directory properly failed";
   else
      reportError "Test invalid2 - reset acls succeeded when it should have failed: $(cat /tmp/acls-test-invalid2-reset)"
   fi
}

test1
test2
test3
test4
test5
test6
test7

invalid1
invalid2


echo "---- All tests passed ----"

#echo "----- Log file:"
#cat /var/log/rstudio/rstudio-server/rserver-acls.log






