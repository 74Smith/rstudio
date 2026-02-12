#
# CMakeLists.txt
#
# Copyright (C) 2022 by Posit Software, PBC
#
# This program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#
#

# set minimum version
cmake_minimum_required(VERSION 3.4.3)

IF (RSTUDIO_SERVER AND NOT RSTUDIO_CONFIG_MONITOR_ONLY)
  # defines GO and GO_PATH
  include("${CMAKE_CURRENT_LIST_DIR}/CMakeGoTools.txt")

  add_subdirectory(git-credential)
  add_subdirectory(supervisor)
  add_subdirectory(user_service)
  add_subdirectory(db_migrate)
  add_subdirectory(admin_ui_cpp_gen)
  add_subdirectory(admin_ui)
  add_subdirectory(inspection)
  add_subdirectory(inspection-cli)
  add_subdirectory(upgrade-cli)
endif()
