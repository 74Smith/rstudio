---
output: pdf_document
---
## Project Sharing

### Overview

Project Sharing is a feature of RStudio Server Pro that allows users to work together on RStudio projects. When enabled, a project owner may select any number of other RStudio Server users as project collaborators. RStudio Server manages the permissions of files in the project to ensure that all collaborators can access them, enables multiple collaborators to edit a file simultaneously, and lets collaborators see who else is working inside a project. 

### Prerequisites

#### Access Control Lists

To use Project Sharing, the directories hosting the projects to be shared must be on a volume that supports POSIX Access Control Lists (ACLs). RStudio Server uses ACLs exclusively to grant collaborators access to shared projects; ordinary file permissions are not modified.

Instructions for enabling ACLs vary by Linux distribution and filesystem type (see the [Guide to enabling ACLs on Ubuntu](https://help.ubuntu.com/community/FilePermissionsACLs) or [RedHat](https://access.redhat.com/documentation/en-US/Red_Hat_Enterprise_Linux/6/html/Storage_Administration_Guide/ch-acls.html), for example). Broadly, you will need to ensure that the filesystem is mounted with the `user_xattr` and `acl` attributes, and modify `/etc/fstab` if necessary to persist the attributes.

Note that many Linux distributions now have ACLs enabled by default, so no work may be required here. You can use the `tune2fs` command to see whether your existing filesystem is configured with ACL support.

#### Shared Storage

To use Project Sharing, a directory must be specified to which all users on the server can read and write. In a single-server installation, RStudio uses this location by default:

    /var/lib/rstudio-server/shared-storage

In a load-balanced configuration, however, RStudio does not provide a default, so it is necessary to provision a path both visible to and writeable by all users on the system (typically on the same filesystem on which home directories are mounted). This path can be supplied to RStudio Server via the `shared-storage-path` option.

### Configuration

*/etc/rstudio/rserver.conf*

```ini
shared-storage-path=/var/lib/rstudio-server/shared-storage
```

The `shared-storage-path` option (described above) configures the path used for shared project storage. Note that this storage contains only *links* to shared projects, not the projects themselves, and is used only to make shared projects visible to the users with whom they have been shared. 

*/etc/rstudio/rsession.conf*
```ini
enable-project-sharing=1
```

The `enable-project-sharing` option allows you to globally enable or disable project sharing options; the default is to enable them. Because projects can only be shared with other authorized RStudio Server users, we recommend leaving sharing enabled unless your RStudio Server installation is shared among analysts who should not be permitted to see each others' code or data
