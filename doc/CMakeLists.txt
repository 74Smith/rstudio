#
# CMakeLists.txt
#
# Copyright (C) 2009-12 by RStudio, Inc.
#

cmake_minimum_required(VERSION 2.6)
project (Doc)

include("${CMAKE_CURRENT_SOURCE_DIR}/../CMakeGlobals.txt")

configure_file(tex/cover.tex.in ${CMAKE_CURRENT_SOURCE_DIR}/tex/cover.tex)
configure_file(pandoc-pdf.in ${CMAKE_CURRENT_SOURCE_DIR}/pandoc-pdf)

# build pdf
add_custom_target(pdf_build ALL)
add_custom_command(
   TARGET pdf_build
   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
   COMMAND ./pandoc-pdf)


