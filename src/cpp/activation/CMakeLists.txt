#
# CMakeLists.txt
#
# Copyright (C) 2022 by RStudio, PBC
#

project (RSERVER_ACTIVATION)

# determine target architecture
find_package(TargetArch REQUIRED)
target_architecture(TARGET_ARCHITECTURE)

# override for aarch64
if(TARGET_ARCHITECTURE STREQUAL "unknown")
   if(UNAME_M STREQUAL "aarch64")
      set(TARGET_ARCHITECTURE "aarch64")
   endif()
endif()

# determine platform
if(UNIX)
   if(NOT APPLE)
      set(TARGET_PLATFORM "linux/${TARGET_ARCHITECTURE}")
      set(TURBO_ACTIVATE_LIB "${CMAKE_CURRENT_BINARY_DIR}/librserver${CMAKE_SHARED_LIBRARY_SUFFIX}")
      set(TURBO_FLOAT_LIB "${CMAKE_CURRENT_BINARY_DIR}/librclient${CMAKE_SHARED_LIBRARY_SUFFIX}")
   else()
      set(TARGET_PLATFORM "osx")
      set(TURBO_ACTIVATE_LIB "${CMAKE_CURRENT_BINARY_DIR}/libTurboActivate.dylib")
      set(TURBO_FLOAT_LIB "${CMAKE_CURRENT_BINARY_DIR}/libTurboFloat.dylib")
   endif()
else()
   if("${CMAKE_SIZEOF_VOID_P}" STREQUAL "4")
      set(TARGET_PLATFORM "win32/x86")
   else()
      set(TARGET_PLATFORM "win32/x64")
   endif()
   set(TURBO_ACTIVATE_LIB "${CMAKE_CURRENT_BINARY_DIR}/TurboActivate${CMAKE_SHARED_LIBRARY_SUFFIX}")
   set(TURBO_FLOAT_LIB "${CMAKE_CURRENT_BINARY_DIR}/TurboFloat${CMAKE_SHARED_LIBRARY_SUFFIX}")
endif()

# copy libraries and activation dat file into binary directory
if(UNIX)
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/limelm/${TARGET_PLATFORM}/libTurboActivate${CMAKE_SHARED_LIBRARY_SUFFIX}
                  ${TURBO_ACTIVATE_LIB}
                  COPYONLY)
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/limelm/${TARGET_PLATFORM}/libTurboFloat${CMAKE_SHARED_LIBRARY_SUFFIX}
                  ${TURBO_FLOAT_LIB}
                  COPYONLY)
else()
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/limelm/${TARGET_PLATFORM}/TurboActivate${CMAKE_SHARED_LIBRARY_SUFFIX}
                  ${TURBO_ACTIVATE_LIB}
                  COPYONLY)
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/limelm/${TARGET_PLATFORM}/TurboFloat${CMAKE_SHARED_LIBRARY_SUFFIX}
                  ${TURBO_FLOAT_LIB}
                  COPYONLY)
endif()
set(TURBO_ACTIVATE_DAT "${CMAKE_CURRENT_BINARY_DIR}/license-manager.conf")
if(RSTUDIO_SERVER)
   configure_file(${CMAKE_CURRENT_SOURCE_DIR}/limelm/TurboActivate.dat
                  ${TURBO_ACTIVATE_DAT}
                  COPYONLY)
else()
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/limelm/TurboActivate-Desktop.dat
                  ${TURBO_ACTIVATE_DAT}
                  COPYONLY)
endif()

# configuration
if("$ENV{LIMELM_VERSION_GUID}" STREQUAL "")
   if(RSTUDIO_SERVER)
      # RStudio Workbench
      set(LIMELM_VERSION_GUID "2c36f365521e038cd9e659.78188028")
   else()
      # RStudio Desktop Pro
      set(LIMELM_VERSION_GUID "7a02c7d59b05923defeb1.71432532")
      set(LICENSE_MANAGER_DESKTOP_BUILD TRUE)
   endif()
else()
   set(LIMELM_VERSION_GUID $ENV{LIMELM_VERSION_GUID})
endif()
if("$ENV{LIMELM_STAGING_VERSION_GUID}" STREQUAL "")
   if(RSTUDIO_SERVER)
      set(LIMELM_STAGING_VERSION_GUID "wcggg2vom3vx5xyuppjenmo5fbfoqia")
   else()
      set(LIMELM_STAGING_VERSION_GUID "jb7c7l7qks3zjmwm5xq7hd5gpwk5cda")
   endif()
else()
   set(LIMELM_STAGING_VERSION_GUID $ENV{LIMELM_STAGING_VERSION_GUID})
endif()
if("$ENV{LICENSE_MANAGER_VERIFY_CONFIG}" STREQUAL "")
   if(RSTUDIO_SERVER)
      set(LICENSE_MANAGER_VERIFY_CONFIG "/var/lib/rstudio-server/verify")
   elseif(WIN32)
      # %PROGRAMDATA%\${LICENSE_MANAGER_CONFIG}\verify
      set(LICENSE_MANAGER_VERIFY_CONFIG "RStudio-Desktop")
   else()
      set(LICENSE_MANAGER_VERIFY_CONFIG "/var/lib/rstudio-desktop/verify")
   endif()
else()
   set(LICENSE_MANAGER_VERIFY_CONFIG $ENV{LICENSE_MANAGER_VERIFY_CONFIG})
endif()
if("$ENV{LICENSE_MANAGER_USER_VERIFY_CONFIG}" STREQUAL "")
   # Windows: %LOCALAPPDATA%\${LICENSE_MANAGER_USER_VERIFY_CONFIG}\verify
   # Posix: ~/${LICENSE_MANAGER_USER_VERIFY_CONFIG}/verify
   set(LICENSE_MANAGER_USER_VERIFY_CONFIG "RStudio-Desktop")
else()
   set(LICENSE_MANAGER_USER_VERIFY_CONFIG $ENV{LICENSE_MANAGER_USER_VERIFY_CONFIG})
endif()
if("$ENV{LICENSE_MANAGER_INSTALL_BIN}" STREQUAL "")
   set(LICENSE_MANAGER_INSTALL_BIN "${RSTUDIO_INSTALL_BIN}")
else()
   set(LICENSE_MANAGER_INSTALL_BIN $ENV{LICENSE_MANAGER_INSTALL_BIN})
endif()
if(APPLE AND RSTUDIO_PACKAGE_BUILD)
   if (RSESSION_ALTERNATE_BUILD)
      set(FRAMEWORKS_FOLDER "Frameworks/arm64")
   else()
      set(FRAMEWORKS_FOLDER "Frameworks")
   endif()

   # Gatekeeper requires that .dylib files go into Frameworks
   set(LICENSE_MANAGER_INSTALL_LIBS "${LICENSE_MANAGER_INSTALL_BIN}/../${FRAMEWORKS_FOLDER}")
else()
   set(LICENSE_MANAGER_INSTALL_LIBS "${LICENSE_MANAGER_INSTALL_BIN}")
endif()
if("$ENV{LICENSE_MANAGER_DEFAULT_PORT}" STREQUAL "")
   if(RSTUDIO_SERVER)
      # default license server port for RStudio Server
      set(LICENSE_MANAGER_DEFAULT_PORT "8989")
   else()
      # RStudio Desktop Pro
      set(LICENSE_MANAGER_DEFAULT_PORT "9019")
   endif()
else()
   # used when building a license manager for another RStudio product
   set(LICENSE_MANAGER_DEFAULT_PORT $ENV{LICENSE_MANAGER_DEFAULT_PORT})
endif()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/limelm-config.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/limelm-config.h)


# find TurboActivate and TurboFloat libraries
if(UNIX)
   if(NOT APPLE)
      find_library(LIB_TURBO_ACTIVATE REQUIRED NAMES rserver
                   HINTS ${CMAKE_CURRENT_BINARY_DIR})
      find_library(LIB_TURBO_FLOAT REQUIRED NAMES rclient
                   HINTS ${CMAKE_CURRENT_BINARY_DIR})
   else()
      find_library(LIB_TURBO_ACTIVATE REQUIRED NAMES TurboActivate
                   HINTS ${CMAKE_CURRENT_BINARY_DIR})
      find_library(LIB_TURBO_FLOAT REQUIRED NAMES TurboFloat
                   HINTS ${CMAKE_CURRENT_BINARY_DIR})
   endif()
else()
   find_library(LIB_TURBO_ACTIVATE REQUIRED NAMES TurboActivate
                HINTS ${CMAKE_CURRENT_SOURCE_DIR}/limelm/${TARGET_PLATFORM}/)
   find_library(LIB_TURBO_FLOAT REQUIRED NAMES TurboFloat
                HINTS ${CMAKE_CURRENT_SOURCE_DIR}/limelm/${TARGET_PLATFORM}/)
endif()
if (LIB_TURBO_ACTIVATE)
   message(STATUS "TurboActivate lib: ${LIB_TURBO_ACTIVATE}")
endif()
if (LIB_TURBO_FLOAT)
   message(STATUS "TurboFloat lib: ${LIB_TURBO_FLOAT}")
endif()

# include files
file(GLOB_RECURSE RSERVER_ACTIVATION_HEADER_FILES "*.h*")

# source files
set(RSERVER_ACTIVATION_SOURCE_FILES
   ActivationMain.cpp
   ActivationContext.cpp
   ActivationContextFile.cpp
   ActivationContextLocal.cpp
   ActivationContextRemote.cpp
   ActivationEncryption.cpp
   ActivationOptions.cpp
   ActivationResult.cpp
   ActivationVerifyConfig.cpp
   ActivationSystem.cpp
   LicenseFile.cpp
   LicenseFileKey.cpp
   LicenseFileTrial.cpp
)

if(UNIX)
    if(APPLE)
        set(RSERVER_ACTIVATION_SOURCE_FILES ${RSERVER_ACTIVATION_SOURCE_FILES}
            AppleActivationSystem.cpp
        )
    else()
        set(RSERVER_ACTIVATION_SOURCE_FILES ${RSERVER_ACTIVATION_SOURCE_FILES}
            LinuxActivationSystem.cpp
        )
    endif()

# Win32 specific
else()
    set(RSERVER_ACTIVATION_SOURCE_FILES ${RSERVER_ACTIVATION_SOURCE_FILES}
        Win32ActivationSystem.cpp
    )
endif()

# set include directories
include_directories(
   ${Boost_INCLUDE_DIRS}
   ${CORE_SOURCE_DIR}/include
   ${SHARED_CORE_SOURCE_DIR}/include
   ${EXT_SOURCE_DIR}
   ${CMAKE_CURRENT_SOURCE_DIR}/limelm/include
   ${CMAKE_CURRENT_BINARY_DIR}
)

if(WIN32)

   list(
      APPEND RSERVER_ACTIVATION_SOURCE_FILES
      "${CMAKE_CURRENT_BINARY_DIR}/license-manager.rc")

   configure_file(
      ${CMAKE_CURRENT_SOURCE_DIR}/license-manager.rc.in
      ${CMAKE_CURRENT_BINARY_DIR}/license-manager.rc)

   configure_file(
      ${CMAKE_CURRENT_SOURCE_DIR}/license-manager.exe.manifest
      ${CMAKE_CURRENT_BINARY_DIR}/license-manager.exe.manifest COPYONLY)

endif()

# define executable
add_stripped_executable(license-manager ${RSERVER_ACTIVATION_INCLUDE_FILES}
                                        ${RSERVER_ACTIVATION_SOURCE_FILES})

# set run path after install so the library can be located
if(APPLE)
   if(RSTUDIO_PACKAGE_BUILD)
      set(LINK_FLAGS -Wl,-rpath,@executable_path/../${FRAMEWORKS_FOLDER})
   else()
      set(LINK_FLAGS -Wl,-rpath,@executable_path)
   endif()
else()
   set_target_properties(license-manager PROPERTIES
                         INSTALL_RPATH ${CMAKE_INSTALL_PREFIX}/${LICENSE_MANAGER_INSTALL_BIN})
   set(LINK_FLAGS -Wl,-rpath,'$ORIGIN')
endif()

# set link dependencies
target_link_libraries(license-manager
   rstudio-core
   ${LIB_TURBO_ACTIVATE}
   ${LIB_TURBO_FLOAT}
   ${LINK_FLAGS}
)

if(WIN32)
   target_link_libraries(license-manager Crypt32)
endif()

# installation rules
install(TARGETS license-manager DESTINATION ${LICENSE_MANAGER_INSTALL_BIN})
install(PROGRAMS ${TURBO_ACTIVATE_LIB}
        DESTINATION ${LICENSE_MANAGER_INSTALL_LIBS})
install(PROGRAMS ${TURBO_FLOAT_LIB}
        DESTINATION ${LICENSE_MANAGER_INSTALL_LIBS})
install(PROGRAMS ${TURBO_ACTIVATE_LIB}
        DESTINATION "${LICENSE_MANAGER_INSTALL_LIBS}/arm64")
install(PROGRAMS ${TURBO_FLOAT_LIB}
        DESTINATION "${LICENSE_MANAGER_INSTALL_LIBS}/arm64")
install(FILES ${TURBO_ACTIVATE_DAT}
        DESTINATION ${LICENSE_MANAGER_INSTALL_BIN})

# if doing a package build on MacOS, reroute the OpenSSL libraries to our bundled copies
if(APPLE AND RSTUDIO_PACKAGE_BUILD)
   find_package(OpenSSL REQUIRED QUIET)
   foreach(lib ${OPENSSL_CRYPTO_LIBRARY} ${OPENSSL_SSL_LIBRARY})
      # get the real path to the library (with all symlinks resolved) and filename
      get_filename_component(LIB_PATH "${lib}" REALPATH)
      get_filename_component(LIB_FILE "${LIB_PATH}" NAME)
      # this command does the following:
      # 1. runs otool -L to find the path at which the OpenSSL library is
      #    linked into the executable (this path is unfortunately not canonical
      #    and includes layers of both resolved and unresolved symlinks)
      # 2. extracts the path from the output using grep and awk
      # 3. runs install_name_tool and tells it to replace the path with one that
      #    points to a bundled copy of the same file
      add_custom_command (TARGET license-manager POST_BUILD
         COMMAND install_name_tool -change `otool -L ${CMAKE_CURRENT_BINARY_DIR}/license-manager | grep ${LIB_FILE} | awk '{ print $$1 }'` @executable_path/../${FRAMEWORKS_FOLDER}/${LIB_FILE} ${CMAKE_CURRENT_BINARY_DIR}/license-manager)
   endforeach()

   # do something similar to the above to fix paths to SOCI libraries
   foreach(lib ${SOCI_DEPENDENCIES})
      get_filename_component(LIB_NAME "${lib}" NAME_WE)
      add_custom_command (TARGET license-manager POST_BUILD
          COMMAND install_name_tool -change `otool -L ${CMAKE_CURRENT_BINARY_DIR}/license-manager | grep ${LIB_NAME} | awk '{ print $$1 }'` @executable_path/../${FRAMEWORKS_FOLDER}/$$\(otool -L ${CMAKE_CURRENT_BINARY_DIR}/license-manager | grep ${LIB_NAME} | awk '{ print $$1 }' | xargs basename\) ${CMAKE_CURRENT_BINARY_DIR}/license-manager)
   endforeach()

endif()

