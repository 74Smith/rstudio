#
# CMakeLists.txt
#
# Copyright (C) 2009-17 by RStudio, Inc.
#
# Unless you have received this program directly from RStudio pursuant
# to the terms of a commercial license agreement with RStudio, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#
#

project (RSERVER_ACLS)

add_subdirectory(libnfs4acl)

# include files
file(GLOB_RECURSE ACLS_HEADER_FILES "*.h*")

# source files
set(ACLS_SOURCE_FILES
    AclsMain.cpp
    AclProvider.cpp
    AclsNfs4.cpp
    AclsPosix.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${ACLS_INCLUDE_DIR}
   include
)

# define executable
add_stripped_executable(rserver-acls ${ACLS_SOURCE_FILES} ${ACLS_HEADER_FILES})

# add origin rpath for suse/sles
if(RSTUDIO_PACKAGE_VARIANT STREQUAL "SLES")
   set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
   set_target_properties(rserver-acls PROPERTIES
                         INSTALL_RPATH \$ORIGIN)
endif()

# set link dependencies
target_link_libraries(rserver-acls
   rstudio-core
   acl
   cap
   nfs4acl
   ${ACLS_LIBRARIES}
   ${CRASHPAD_LIBRARIES}
)

# installation rules
install(TARGETS rserver-acls DESTINATION ${RSTUDIO_INSTALL_BIN})



