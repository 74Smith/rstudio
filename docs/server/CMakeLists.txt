#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
#

cmake_minimum_required(VERSION 2.6)
project (Doc)

include("${CMAKE_CURRENT_SOURCE_DIR}/../../CMakeGlobals.txt")

configure_file(cover.tex.in ${CMAKE_CURRENT_SOURCE_DIR}/cover.tex)
configure_file(_bookdown.yml.in ${CMAKE_CURRENT_SOURCE_DIR}/_bookdown.yml)
configure_file(build-book.sh.in ${CMAKE_CURRENT_SOURCE_DIR}/build-book.sh)

# build book
add_custom_target(build_book ALL)
add_custom_command(
   TARGET build_book
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ./build-book.sh)

