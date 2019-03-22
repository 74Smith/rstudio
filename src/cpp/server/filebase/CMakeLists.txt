#
# CMakeLists.txt
#
# Copyright (C) 2009-15 by RStudio, Inc.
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

project(FILEBASE)

# include files
file(GLOB_RECURSE FILEBASE_HEADER_FILES "*.h*")

# set include directories
include_directories(
   ${CORE_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
   ${TESTS_INCLUDE_DIR}
   ${FILEBASE_INCLUDE_DIR}
)

set(FILEBASE_SOURCE_FILES
   Filebase.cpp
   FilebaseEventListener.cpp
   FilebaseEvents.cpp
   FilebaseNode.cpp
)

add_stripped_executable(filebase
  ${FILEBASE_SOURCE_FILES}
  FilebaseMain.cpp
)

# add origin rpath for suse/sles
if(RSTUDIO_PACKAGE_VARIANT STREQUAL "SLES")
   set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
   set_target_properties(filebase PROPERTIES
                         INSTALL_RPATH \$ORIGIN)
endif()

# set link dependencies
target_link_libraries(filebase
   rstudio-core
   ${Boost_LIBRARIES}
   ${CRASHPAD_LIBRARIES}
)

# define executable (for running unit tests)
if (RSTUDIO_UNIT_TESTS_ENABLED)

   file(GLOB_RECURSE FILEBASE_TEST_FILES "*Tests.cpp")

   add_executable(filebase-tests
      TestMain.cpp
      ${FILEBASE_SOURCE_FILES}
      ${FILEBASE_TEST_FILES}
      ${CORE_HEADER_FILES}
   )

   target_link_libraries(filebase-tests
      rstudio-core
      ${Boost_LIBRARIES}
      ${CRASHPAD_LIBRARIES}
   )
endif()

if(NOT RSTUDIO_SESSION_WIN64)
   install(TARGETS filebase DESTINATION ${RSTUDIO_INSTALL_BIN})
endif()
