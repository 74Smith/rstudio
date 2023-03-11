: acls unit tests

For testing the rserver-acls program, used by rserver to reassign file system acls for project sharing.

:: Scripts

* test-fserver-acls.sh - runs a test including: creating base and project directories, assigning default permissions, running rserver-acls to update the list of users with acls, and validates that each user can or cannot access the project as appropriate.

* runTests.sh - runs the test-rserver-acls.sh script for all support configurations


:: Requirements

* Must run as root
* Must support nfs3/posix acls to use the -3 option and nfs4 to use the -4 option
* Must ensure test-rserver-acls.sh variables for USR1, USR2, and USR3, and groups are set appropriately
* Run an a node with rstudio-server installed for access to rserver-acls and the config files

:: Diagnostics

Look in /var/log/rstudio/rstudio-server/rserver-acls.log for details of what rserver-acls did on each run.
