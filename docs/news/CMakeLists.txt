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
add_custom_target(build_news ALL)
add_custom_command(
   TARGET build_news
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ./build-news.sh)

