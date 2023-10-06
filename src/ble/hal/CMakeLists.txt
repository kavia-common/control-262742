#######################################################################
# If not stated otherwise in this file or this component's LICENSE file the
# following copyright and licenses apply:
#
# Copyright 2017-2020 Sky UK
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#######################################################################
# Sets the minimum version of CMake required to build.
#
# Note: there is a bug in cmake version 3.8 -> 3.10 that causes the build
# to fail when automoc is enabled (https://gitlab.kitware.com/cmake/cmake/commit/952fc65d140a1b36fc2e580d7ca89de231a04412)
# hence why the minimum version is set to 3.11
cmake_minimum_required( VERSION 3.10.3 )

# Project setup
project( ctrlm-ble-rcu VERSION 1.0.0 )

# Set the major and minor version numbers (also used by plugins)
set( CTRLMBLERCU_MAJOR_VERSION 1 )
set( CTRLMBLERCU_MINOR_VERSION 0 )
set( CTRLMBLERCU_MICRO_VERSION 0 )



# CMake seems to mix between different case for the build type,
# so convert it to all uppercase and use that from now on
if( NOT CMAKE_BUILD_TYPE )
    set( CMAKE_BUILD_TYPE "Debug")
endif()
string( TOUPPER "${CMAKE_BUILD_TYPE}" BUILD_TYPE )


# Set the 'AI' build type defines for removing some of the code on release builds
add_definitions( -DAI_DEBUG=1 -DAI_RELEASE=2 )
if( BUILD_TYPE STREQUAL "RELEASE" )
    add_definitions( -DAI_BUILD_TYPE=AI_RELEASE )
elseif( BUILD_TYPE STREQUAL "DEBUG" )
    add_definitions( -DAI_BUILD_TYPE=AI_DEBUG )
else()
    message( FATAL_ERROR "BUILD_TYPE '${BUILD_TYPE}' not supported" )
endif()


# Add definition to determine RDK build
if( RDK STREQUAL "TRUE" )
set( RDK TRUE )
add_definitions( -DRDK )
endif()


# Enable C++14 support. The following tells cmake to always add the -std=c++14
# flag (nb - if CMAKE_CXX_EXTENSIONS is ON then we'll get -std=gnu++14 instead)
set( CMAKE_CXX_STANDARD          14  )
set( CMAKE_CXX_STANDARD_REQUIRED ON  )
set( CMAKE_CXX_EXTENSIONS        OFF )



# Set linux variable if building for linux systems (cmake doesn't do this
# by default)
string( TOUPPER "${CMAKE_SYSTEM_NAME}" SYSTEM_NAME )
if( ${SYSTEM_NAME} STREQUAL "LINUX" )
    set( LINUX TRUE )
endif()


# Enable GNU extensions on linux builds
if( LINUX )
    add_definitions( -D_GNU_SOURCE )
endif()


# Thread is just the generic lib link for the pthread libraries (on platforms
# that don't have a separate pthread library this is a NOP)
find_package( Threads REQUIRED )

# Find includes in corresponding build directories
set( CMAKE_INCLUDE_CURRENT_DIR ON )

# Instruct CMake to run moc automatically when needed.
set( CMAKE_AUTOMOC ON )

# Instruct CMake to run rcc automatically when needed and not to compress the resources
set( CMAKE_AUTORCC ON )
set( CMAKE_AUTORCC_OPTIONS "-no-compress" )

# Add our local cmake directory to search for components
set( CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_CURRENT_LIST_DIR}/cmake" )



# The following disables an annoying warning "<blah> will change in GCC X.XX"
add_compile_options( -Wno-psabi )


# Add the tools on debug builds
if( BUILD_TYPE STREQUAL "DEBUG" )
#    add_subdirectory( tools )
endif()


# Check if we libudev, it's needed for monitoring for the addition / removal
# of linux input event device nodes
find_package( udev )
if( UDEV_FOUND )
    add_definitions( -DHAVE_LIBUDEV=1 )
endif()

#add_definitions( -DENABLE_BLERCU_CONN_PARAM_CHANGER=1 )

#EGTODO:
#find_package(BTMGR)
#if(BTMGR_FOUND)
#    message("Found BTMGR")
#else(BTMGR_FOUND)
#     message( SEND_ERROR "cannot find BTMGR" )
#endif(BTMGR_FOUND)

find_package(jansson REQUIRED)
if(JANSSON_FOUND)
    message("Found jansson")
else(JANSSON_FOUND)
     message( SEND_ERROR "cannot find jansson" )
endif(JANSSON_FOUND)

find_package(gio REQUIRED)
if(GIO_FOUND)
    message("Found gio")
else(GIO_FOUND)
     message( SEND_ERROR "cannot find gio" )
endif(GIO_FOUND)

find_package(gobject REQUIRED)
if(GOBJECT_FOUND)
    message("Found gobject")
else(GOBJECT_FOUND)
     message( SEND_ERROR "cannot find gobject" )
endif(GOBJECT_FOUND)

find_package(glib REQUIRED)
if(GLIB_FOUND)
    message("Found glib")
else(GLIB_FOUND)
     message( SEND_ERROR "cannot find glib" )
endif(GLIB_FOUND)

find_package(CTRLM REQUIRED)
if(CTRLM_FOUND)
    message("Found ctrlm include dir = ${CTRLM_INCLUDE_DIR}")
else(CTRLM_FOUND)
     message( SEND_ERROR "cannot find ctrlm" )
endif(CTRLM_FOUND)


# Add the top level source directory to the include paths
include_directories( ${CMAKE_CURRENT_LIST_DIR} )

# Add all the sub-dirs / modules
# add_subdirectory( services )
add_subdirectory( utils )
add_subdirectory( dbus )
add_subdirectory( blercu )
add_subdirectory( configsettings )
#add_subdirectory( bleconnparamchanger )
if( BUILD_TYPE STREQUAL "DEBUG" )
#    add_subdirectory( monitors )
endif()


# Creates and names the executable
add_library( ctrlm-ble-rcu SHARED 

        # The objects from the sub-directories
        $<TARGET_OBJECTS:utils>
        $<TARGET_OBJECTS:dbus>
        $<TARGET_OBJECTS:blercu>
        # $<TARGET_OBJECTS:services>
        $<TARGET_OBJECTS:configsettings>
        # $<TARGET_OBJECTS:bleconnparamchanger>
        # $<$<CONFIG:Debug>:$<TARGET_OBJECTS:monitors>>

)
set_target_properties( ctrlm-ble-rcu PROPERTIES
    SOVERSION      "${CTRLMBLERCU_MAJOR_VERSION}.${CTRLMBLERCU_MINOR_VERSION}.${CTRLMBLERCU_MICRO_VERSION}"
)

# Specifies libraries CMake should link to your target. You
# can link multiple libraries, such as libraries you define in this
# build script, prebuilt third-party libraries, or system libraries.


target_link_libraries( # Specifies the target executable
        ctrlm-ble-rcu

        # Link against libudev
        UDEV::libudev

        # Adds pthread support (if it's a separate library on target)
        Threads::Threads

        jansson::libjansson

        gio::libgio
        gobject::libgobject
        glib::libglib

        libctrlm
        )

message("XLOG_MODULE_ID = ${XLOG_MODULE_ID}")

target_compile_definitions(
        ctrlm-ble-rcu

        PRIVATE
        -DCTRLMBLERCU_VERSION=\"${CTRLMBLERCU_MAJOR_VERSION}.${CTRLMBLERCU_MINOR_VERSION}.${CTRLMBLERCU_MICRO_VERSION}\"
        )


# Specifies the install targets; this includes where to install the actual
# binary and any other support files (ie. dbus config files)

install(
        TARGETS ctrlm-ble-rcu

        RUNTIME
        DESTINATION sbin

)