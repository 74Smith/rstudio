#
# CMakeLists.txt
#
# Copyright (C) 2017-19 by RStudio, Inc.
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

project (JOB_LAUNCHER_IMPLS)

# include files
file(GLOB_RECURSE JOB_LAUNCHER_IMPLS_HEADER_FILES "include" "*.h*")

# source files
set (JOB_LAUNCHER_IMPLS_SOURCE_FILES
   ApiBase.cpp
   FileOutputStream.cpp
   FrameworkCommunicator.cpp
   Job.cpp
   JobPruner.cpp
   JobRepository.cpp
   JobStatusNotifier.cpp
   JobStatusStream.cpp
   OptionsBase.cpp
   OutputStream.cpp
   ProcessSpawning.cpp
   ResourceUtilizationStream.cpp
   Util.cpp
   EntryPoint.cpp)

# include directories
include_directories(
   include
   ${CMAKE_CURRENT_BINARY_DIR}
   ${CORE_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
   ${JOB_LAUNCHER_SOURCE_DIR}/include
)

# define static library
add_library(rstudio-launcher-impls-lib STATIC ${JOB_LAUNCHER_IMPLS_SOURCE_FILES} ${JOB_LAUNCHER_IMPLS_HEADER_FILES})
define_source_file_names(rstudio-launcher-impls-lib)
target_link_libraries(rstudio-launcher-impls-lib
   rstudio-core
   rstudio-launcher-lib
)

# cluster impl directories
add_subdirectory(local)
add_subdirectory(kubernetes)
add_subdirectory(slurm)
