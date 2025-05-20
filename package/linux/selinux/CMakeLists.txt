#
# CMakeLists.txt
#
# Copyright (C) 2025 by Posit Software, PBC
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

cmake_minimum_required(VERSION 3.10)
project(selinux)

# configure cpack install location
set(CPACK_SET_DESTDIR "ON")
set(CPACK_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# package metadata
set(CPACK_PACKAGE_NAME "rstudio-workbench-selinux")
set(CPACK_PACKAGE_DESCRIPTION "SELinux policy module for rstudio-workbench")
set(CPACK_PACKAGE_VENDOR "Posit Software")
set(CPACK_PACKAGE_CONTACT "RStudio <info@posit.co>")

# read distro information from standard location
set(IS_RHEL "OFF")
set(DISTRO_NAME "generic")
set(DISTRO_PRETTY_NAME "")
set(DISTRO_ID "")
set(DISTRO_VERSION "")
set(DISTRO_CODENAME "")
set(DISTRO_TYPE "unknown")
if(EXISTS "/etc/os-release")
  file(STRINGS "/etc/os-release" OS_RELEASE_LINES)
  foreach(LINE ${OS_RELEASE_LINES})
    string(REGEX MATCH "^[^=]+" KEY ${LINE})
    string(REPLACE "${KEY}=" "" VAL ${LINE})
    string(REPLACE "\"" "" VAL ${VAL})
    if(KEY STREQUAL "ID")
      set(DISTRO_ID ${VAL})
    elseif(KEY STREQUAL "ID_LIKE")
      string(FIND ${VAL} "rhel" FOUND)
      if(FOUND GREATER_EQUAL 0)
        set(IS_RHEL "ON")
      endif()
    elseif(KEY STREQUAL "VERSION_ID")
      string(REGEX MATCH "^[0-9]+" DISTRO_VERSION ${VAL})
    elseif(KEY STREQUAL "VERSION_CODENAME")
      set(DISTRO_CODENAME ${VAL})
    elseif(KEY STREQUAL "NAME")
      set(DISTRO_NAME ${VAL})
    elseif(KEY STREQUAL "PRETTY_NAME")
      set(DISTRO_PRETTY_NAME ${VAL})
    endif()
  endforeach()
endif()
if(DISTRO_PRETTY_NAME STREQUAL "")
  set(DISTRO_PRETTY_NAME ${DISTRO_NAME})
endif()
if(IS_RHEL)
  set(PACKAGE_SUFFIX "-rhel${DISTRO_VERSION}")
  set(DISTRO_TYPE "redhat")
elseif(NOT DISTRO_CODENAME STREQUAL "")
  set(PACKAGE_SUFFIX "-${DISTRO_CODENAME}")
  set(DISTRO_TYPE "debian")
elseif(DISTRO_ID STREQUAL "gentoo")
  # This is not officially supported and is only included for completeness
  set(PACKAGE_SUFFIX "-gentoo")
  set(DISTRO_TYPE "gentoo")
elseif(NOT DISTRO_ID STREQUAL "")
  set(PACKAGE_SUFFIX "-${DISTRO_ID}${DISTRO_VERSION}")
  if(DISTRO_ID STREQUAL "rhel")
    set(DISTRO_TYPE "redhat")
  endif()
else()
  set(PACKAGE_SUFFIX "")
endif()

message(STATUS "Packaging SELinux policy for ${DISTRO_PRETTY_NAME}")

# Find where the distro stores its .pp files
if(NOT DEFINED SELINUX_PACKAGE_PATH)
  if(EXISTS "/usr/share/selinux/packages/targeted/")
    set(SELINUX_PACKAGE_PATH "/usr/share/selinux/packages/targeted/")
  elseif(EXISTS "/usr/share/selinux/packages/")
    set(SELINUX_PACKAGE_PATH "/usr/share/selinux/packages/")
  elseif(EXISTS "/usr/share/selinux/default/")
    set(SELINUX_PACKAGE_PATH "/usr/share/selinux/default/")
  else()
    # Some distros use different paths, so search for an existing policy file and imitate it
    file(GLOB_RECURSE SELINUX_PACKAGE_PATH FOLLOW_SYMLINKS "/usr/share/selinux/*.pp*")
    list(GET SELINUX_PACKAGE_PATH 0 SELINUX_PACKAGE_PATH)
    get_filename_component(SELINUX_PACKAGE_PATH ${SELINUX_PACKAGE_PATH} DIRECTORY)
  endif()
endif()

# Find where the distro stores its selinux Makefile
if(NOT DEFINED SELINUX_DEVEL_PATH)
  if(EXISTS "/usr/share/selinux/devel/include/Makefile")
    set(SELINUX_DEVEL_PATH "/usr/share/selinux/devel/include")
  else()
    # Some distros use different paths, so search for an existing policy file and imitate it
    file(GLOB_RECURSE SELINUX_DEVEL_PATH FOLLOW_SYMLINKS "/usr/share/selinux/*/Makefile")
    list(GET SELINUX_DEVEL_PATH 0 SELINUX_DEVEL_PATH)
    get_filename_component(SELINUX_DEVEL_PATH ${SELINUX_DEVEL_PATH} DIRECTORY)
  endif()
endif()

# configure the paths in the file context list
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/workbench.fc.in
               ${CMAKE_CURRENT_SOURCE_DIR}/workbench.fc)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/workbench_filecon.sh.in
               ${CMAKE_CURRENT_SOURCE_DIR}/workbench_filecon.sh)

# compile the policy module using the selinux Makefile
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench.pp
                          ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench.xml
                          ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench_selinux.8
                          ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench_server_selinux.8
                          ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench_worker_selinux.8
                   COMMAND bash ARGS ${CMAKE_CURRENT_SOURCE_DIR}/buildpolicy.sh ${DISTRO_TYPE}
                   COMMAND mv ARGS ${CMAKE_CURRENT_SOURCE_DIR}/workbench.pp ${CMAKE_CURRENT_SOURCE_DIR}/*.8 ${CMAKE_CURRENT_SOURCE_DIR}/workbench.xml ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/
                   MAIN_DEPENDENCY ${CMAKE_CURRENT_SOURCE_DIR}/workbench.te.in
                   DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/workbench.fc
                           ${CMAKE_CURRENT_SOURCE_DIR}/workbench.te.in
                           ${CMAKE_CURRENT_SOURCE_DIR}/workbench.if
                           ${CMAKE_CURRENT_SOURCE_DIR}/metadata.xml
                           ${CMAKE_CURRENT_SOURCE_DIR}/buildpolicy.sh)

# install the module and the man pages to the appropriate paths
add_custom_target(selinux ALL
                  DEPENDS ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench.pp
                          ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench.xml
                          ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench_selinux.8
                          ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench_worker_selinux.8
                          ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench_server_selinux.8)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench.pp
        DESTINATION ${SELINUX_PACKAGE_PATH})
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/workbench.if
              ${CMAKE_CURRENT_SOURCE_DIR}/workbench.fc
              ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench.xml
              ${CMAKE_CURRENT_SOURCE_DIR}/workbench_filecon.sh
        DESTINATION ${SELINUX_DEVEL_PATH}/workbench/)

# Don't use CMAKE_INSTALL_MANDIR because that honors CMAKE_INSTALL_PREFIX, which we don't want
install(FILES ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench_selinux.8
              ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench_worker_selinux.8
              ${CMAKE_CURRENT_BINARY_DIR}${CMAKE_FILES_DIRECTORY}/workbench_server_selinux.8
        DESTINATION /usr/share/man/man8)

# prepare the installation/uninstallation scripts
if(IS_RHEL)
  set(CHECK_UNINSTALL_CONDITION "[ $1 -eq 0 ]")
  set(PACKAGE_ARCH "noarch")
else()
  set(CHECK_UNINSTALL_CONDITION "/bin/true")
  set(PACKAGE_ARCH "all")
endif()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/postinst.in
               ${CMAKE_CURRENT_BINARY_DIR}/postinst)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/prerm.in
               ${CMAKE_CURRENT_BINARY_DIR}/prerm)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/triggers.in
               ${CMAKE_CURRENT_BINARY_DIR}/triggers)

set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}${PACKAGE_SUFFIX}-${CPACK_PACKAGE_VERSION}-${PACKAGE_ARCH}")
string(REPLACE "+" "-" CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_FILE_NAME}")
string(TOLOWER "${CPACK_PACKAGE_FILE_NAME}" CPACK_PACKAGE_FILE_NAME)

# rpm-specific
set(CPACK_RPM_SPEC_INSTALL_POST "/bin/true")
set(CPACK_RPM_POST_INSTALL_SCRIPT_FILE "${CMAKE_CURRENT_BINARY_DIR}/postinst")
set(CPACK_RPM_POST_UNINSTALL_SCRIPT_FILE "${CMAKE_CURRENT_BINARY_DIR}/prerm")

set(CPACK_RPM_PACKAGE_SUMMARY "${CPACK_PACKAGE_DESCRIPTION}")
set(CPACK_RPM_PACKAGE_LICENSE "AGPL v.3.0")
set(CPACK_RPM_PACKAGE_GROUP "Development/Tools")
set(CPACK_RPM_PACKAGE_ARCHITECTURE "noarch")
set(CPACK_RPM_PACKAGE_REQUIRES "policycoreutils-python-utils, libselinux-utils")
set(CPACK_RPM_PACKAGE_REQUIRES_POST "selinux-policy-base, policycoreutils-python-utils")
set(CPACK_RPM_PACKAGE_REQUIRES_POSTUN "policycoreutils-python-utils")
set(CPACK_RPM_SPEC_MORE_DEFINE "%triggerin -- rstudio-workbench, rstudio-server\nbash ${SELINUX_DEVEL_PATH}/workbench/workbench_filecon.sh")
set(CPACK_RPM_PACKAGE_SUGGESTS "rstudio-workbench")
set(CPACK_RPM_PACKAGE_AUTOREQPROV " no")

# debian-specific
file(COPY ${CMAKE_CURRENT_BINARY_DIR}/postinst
          ${CMAKE_CURRENT_BINARY_DIR}/prerm
          ${CMAKE_CURRENT_BINARY_DIR}/triggers
          DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/debian-control
          FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ
          GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${CMAKE_CURRENT_BINARY_DIR}/debian-control/postinst;${CMAKE_CURRENT_BINARY_DIR}/debian-control/prerm;${CMAKE_CURRENT_BINARY_DIR}/debian-control/triggers")

set(CPACK_DEBIAN_PACKAGE_DESCRIPTION "${CPACK_PACKAGE_DESCRIPTION}")
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "all")
set(CPACK_DEBIAN_PACKAGE_DEPENDS "selinux-policy-default, policycoreutils, selinux-utils")
set(CPACK_DEBIAN_PACKAGE_SUGGESTS "rstudio-workbench")
set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION TRUE)
set(CPACK_DEBIAN_COMPRESSION_TYPE "xz")

# build package
include(CPack)
