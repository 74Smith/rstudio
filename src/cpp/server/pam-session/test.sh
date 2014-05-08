#!/bin/bash

# username and password to authenticate
USERNAME=$USER
PASSWORD="<my-password>"

# user to run under when not running as root
SERVER_USER=$USER

# PAM profile to use (the 'su' PAM profile or any other
# profile with pam_rootok.so does not require a password)
PAM_PROFILE=su

# create a json launch profile to pass to the pam-session wrapper
# (stdStreamBehavior: 2 means passthrough standard streams)
cat << EOF > /tmp/launch_profile
{
    "executablePath" : "/usr/bin/R",
    "username" : "$USERNAME",
    "password" : "$PASSWORD",
    "config" : {
        "args" : {
            "--vanilla" : "",
            "--slave": "",
            "-e" : "writeLines(readLines('stdin'))"
        },
        "environment" : {
            "LD_LIBRARY_PATH" : "/usr/lib/R/lib:/lib:/usr/lib/x86_64-linux-gnu:/usr/lib/jvm/java-7-openjdk-amd64/jre/lib/amd64/server",
            "R_DOC_DIR" : "/usr/share/R/doc",
            "R_HOME" : "/usr/lib/R",
            "R_INCLUDE_DIR" : "/usr/share/R/include",
            "R_SHARE_DIR" : "/usr/share/R/share"
        },
        "stdInput" : "here is the input\n",
        "priority" : 0,
        "memoryLimitBytes": 0,
        "stackLimitBytes" : 0,
        "userProcessesLimit": 0,
        "cpuLimit": 0,
        "niceLimit": 0,
        "filesLimit": 0,
        "cpuAffinity" : [],
        "stdStreamBehavior" : 2
    }
}
EOF

# call pam-session with:
#    stdin: json launch profile
#    --server-user   Non-root user the server is running under
#    --pam-profile   PAM profile to use (su requires no password)
sudo sh -c "./pam-session  \
                --server-user=$SERVER_USER \
                --pam-profile=$PAM_PROFILE \
            < /tmp/launch_profile"

# check for failure to authenticate
if [ $? -eq 2 ]; then
   echo "Incorrect password entered"
fi





