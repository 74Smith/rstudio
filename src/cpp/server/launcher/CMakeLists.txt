#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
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

project (LAUNCHER)

# include files
file(GLOB_RECURSE LAUNCHER_HEADER_FILES "*.h*")

# find PAM
find_package(PAM REQUIRED)

# source files
set(LAUNCHER_SOURCE_FILES
   LauncherMain.cpp
   LauncherOptions.cpp
)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${MONITOR_SOURCE_DIR}/include
   ${PAM_INCLUDE_DIR}
)


# define executable
add_executable(rserver-launcher
               ${LAUNCHER_SOURCE_FILES} ${LAUNCHER_HEADER_FILES})

# set link dependencies
target_link_libraries(rserver-launcher
   rstudio-core
   rstudio-monitor
   ${PAM_LIBRARIES}
)

# installation rules
install(TARGETS rserver-launcher DESTINATION ${RSTUDIO_INSTALL_BIN})




