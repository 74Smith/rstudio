#
# CMakeLists.txt
#
# Copyright (C) 2022 by RStudio, PBC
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
   LauncherServer.cpp
   LauncherSessionSetup.cpp
)

# generate config file
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/launcher-config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/launcher-config.h)

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SERVER_CORE_SOURCE_DIR}/include
   ${MONITOR_SOURCE_DIR}/include
   ${PAM_INCLUDE_DIR}
   ${EXT_SOURCE_DIR}
   ${CMAKE_CURRENT_BINARY_DIR}
)


# define executable
add_stripped_executable(rserver-launcher
               ${LAUNCHER_SOURCE_FILES} ${LAUNCHER_HEADER_FILES})

# set link dependencies
target_link_libraries(rserver-launcher
   rstudio-core
   rstudio-server-core
   rstudio-monitor
   ${PAM_LIBRARIES}
)

# installation rules
install(TARGETS rserver-launcher DESTINATION ${RSTUDIO_INSTALL_BIN})
install(DIRECTORY www-launcher DESTINATION ${RSTUDIO_INSTALL_SUPPORTING})

if (RSTUDIO_UNIT_TESTS_ENABLED)
   # Use gtest from vendor directory
   set(GTEST_SOURCE_DIR ${CMAKE_SOURCE_DIR}/src/cpp/tests/cpp/tests/vendor/gtest)
   include_directories(${GTEST_SOURCE_DIR}/include)

   # Add Google Test if not already added
   if(NOT TARGET gtest)
      add_subdirectory(${GTEST_SOURCE_DIR} gtest-build EXCLUDE_FROM_ALL)
   endif()

   file(GLOB_RECURSE LAUNCHER_TEST_FILES "*Tests.cpp")

   add_executable(rserver-launcher-tests
      TestMain.cpp
      LauncherSessionSetup.cpp
      LauncherOptions.cpp
      ${LAUNCHER_TEST_FILES}
      ${LAUNCHER_HEADER_FILES}
   )

   target_link_libraries(rserver-launcher-tests
      rstudio-core
      rstudio-server-core
      rstudio-monitor
      gtest
      pthread
      ${PAM_LIBRARIES}
   )

   enable_testing()
   include(GoogleTest)
   gtest_discover_tests(rserver-launcher-tests)
endif()


