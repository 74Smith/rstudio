#
# CMakeLists.txt
#
# Copyright (C) 2023 by Posit Software, PBC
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

cmake_minimum_required(VERSION 3.4.3)
project(USER_SERVICE_NSS)
# Locate cargo instance
find_program(CARGO cargo)

# Print Cargo version
execute_process(COMMAND ${CARGO} --version OUTPUT_VARIABLE CARGO_VERSION)
message(STATUS "[RUST] Found Cargo: ${CARGO} (${CARGO_VERSION})")

set(_RUST_TARGETDIR ${CMAKE_CURRENT_BINARY_DIR})
set(ARGS --target-dir ${_RUST_TARGETDIR})

set(_RUST_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE INTERNAL "") 

set(USER_SERVICE_NSS_NAME nss_pwb)

# Add release or debug args
if (CMAKE_BUILD_TYPE STREQUAL "Debug")
   message(STATUS "[RUST] Using debug build")
   set(_RUST_OUTDIR ${_RUST_TARGETDIR}/debug)
else()
   message(STATUS "[RUST] Using release build")
   set(ARGS ${ARGS} --release)
	set(_RUST_OUTDIR ${_RUST_TARGETDIR}/release)
endif()

add_custom_target(${USER_SERVICE_NSS_NAME} ALL
   COMMAND ${CMAKE_COMMAND} -E env
	${CARGO} build ${ARGS}
	WORKING_DIRECTORY ${_RUST_DIR}
	DEPENDS ${_RUST_DIR}
	)

# Add the same as a custom command to auto build
add_custom_command(
	OUTPUT ${_RUST_OUTDIR}/lib${USER_SERVICE_NSS_NAME}.so
	COMMAND ${CMAKE_COMMAND} -E env 
	${CARGO} build ${ARGS}
	WORKING_DIRECTORY ${_RUST_DIR}
	DEPENDS ${_RUST_DIR}
	)

# Add a target to test the rust library
set(_TEST_CMD "${USER_SERVICE_NSS_NAME}-test")
add_custom_target(${_TEST_CMD} 
	COMMAND ${CARGO} test ${ARGS}
	WORKING_DIRECTORY ${_RUST_DIR}
	DEPENDS ${_RUST_DIR}
	)

# Add a target to clean the rust library
set(_CLEAN_CMD "${USER_SERVICE_NSS_NAME}-clean")
add_custom_target(${_CLEAN_CMD} 
	COMMAND ${CARGO} clean ${ARGS}
	WORKING_DIRECTORY ${_RUST_DIR}
	)

install(
	PROGRAMS ${_RUST_OUTDIR}/lib${USER_SERVICE_NSS_NAME}.so
	DESTINATION ${RSTUDIO_INSTALL_BIN} 
	)

if(NOT RSTUDIO_PACKAGE_BUILD)
   set(USER_SERVICE_NSS_INSTALL ${CMAKE_INSTALL_PREFIX}/${RSTUDIO_INSTALL_BIN}/lib${USER_SERVICE_NSS_NAME}.so)
   message(STATUS "${USER_SERVICE_NSS_INSTALL}")
  
   # Forcibly set the cmake install prefix to /usr so we can obtain the correct libdir for installing a symlink
   set(CMAKE_INSTALL_PREFIX /usr)
   include(GNUInstallDirs)
   message(STATUS "[RUST] libnss_pwb SYMLINK DIR: ${CMAKE_INSTALL_FULL_LIBDIR}" )

   # Install symlink to the library in /usr/lib
   install(
      CODE "execute_process( \
      COMMAND ${CMAKE_COMMAND} -E create_symlink \
      ${USER_SERVICE_NSS_INSTALL} \
      ${CMAKE_INSTALL_FULL_LIBDIR}/lib${USER_SERVICE_NSS_NAME}.so.2)"
      )
   # Update nsswitch.conf to include the new library
   install(CODE "execute_process(COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/insert_nss_entry.sh)")
else()
   # Forcibly set the cmake install prefix to /usr so we can obtain the correct libdir for installing a symlink
   set(CMAKE_INSTALL_PREFIX /usr)
   include(GNUInstallDirs)
   message(STATUS "[RUST] libnss_pwb SYMLINK DIR: ${CMAKE_INSTALL_FULL_LIBDIR}" )

   # Instead of installing here, just set a variable for the symlink install location for the postinst script
   set(USER_SERVICE_NSS_SYMLINK_INSTALL ${CMAKE_INSTALL_FULL_LIBDIR})
   # make USER_SERVICE_NSS_SYMLINK_INSTALL global using CACHE INTERNAL
   set(USER_SERVICE_NSS_SYMLINK_INSTALL ${USER_SERVICE_NSS_SYMLINK_INSTALL} CACHE INTERNAL "")
endif()
