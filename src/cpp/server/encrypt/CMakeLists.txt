#
# CMakeLists.txt
#
# Copyright (C) 2022 by RStudio, PBC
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

project (RSERVER_ENCRYPT)

# include files
file(GLOB_RECURSE ENCRYPT_HEADER_FILES "*.h*")

# source files
set(ENCRYPT_SOURCE_FILES
    EncryptMain.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${ENCRYPT_INCLUDE_DIR}
   include
)

# define executable
add_stripped_executable(rserver-encrypt ${ENCRYPT_SOURCE_FILES} ${ENCRYPT_HEADER_FILES})

# set link dependencies
target_link_libraries(rserver-encrypt
   rstudio-core
   rstudio-server-core
   ${ENCRYPT_LIBRARIES}
   ${CRASHPAD_LIBRARIES}
)

# installation rules
install(TARGETS rserver-encrypt DESTINATION ${RSTUDIO_INSTALL_BIN})



