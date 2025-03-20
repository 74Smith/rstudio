#
# CMakeLists.txt
#
# Copyright (C) 2022 by RStudio, PBC
#

cmake_minimum_required(VERSION 2.6)
project (Doc)

# set date
string(TIMESTAMP TODAY "%m-%d-%Y")

# build news
add_custom_target(build ALL)
add_custom_command(
   TARGET build
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ./build-news.sh)

# Test target to look for broken internal docs links
add_custom_target(check_links
COMMAND ${CMAKE_COMMAND} -E echo "Checking news build for broken links..."
COMMAND ../test/check-links.sh
WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
DEPENDS build
)

# Create a generic test target to run any and all tests
add_custom_target(test ALL
DEPENDS check_links
)
