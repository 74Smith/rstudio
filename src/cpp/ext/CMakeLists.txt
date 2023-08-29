#
# CMakeLists.txt
#
# Copyright (C) 2022 by Posit Software, PBC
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

project (EXT)

add_subdirectory(fmt)

set(ENABLE_PULL OFF)
set(ENABLE_PUSH OFF)
set(ENABLE_TESTING OFF)
set(USE_THIRDPARTY_LIBRARIES OFF)
set(OVERRIDE_CXX_STANDARD_FLAGS OFF)
set(GENERATE_PKGCONFIG OFF)
if (RSTUDIO_SERVER)
  add_subdirectory(prometheus-cpp)
endif()

