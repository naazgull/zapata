cmake_minimum_required(VERSION 3.18)

project(zapata VERSION 2.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_COLOR_DIAGNOSTICS ON)

option(WITH_ASAN "Enable address sanitizer" OFF)
option(WITH_UBSAN "Enable undefined-behavior sanitizer" OFF)
option(WITH_TSAN "Enable thread sanitizer" OFF)
option(WITH_EXCEPTION_PROPAGATION
  "Whether or not to catch exceptions (debugging)" OFF)
option(WITH_ALLOCATOR_DEBUGGING
  "Enable allocator debugging by keeping the list of allocated chunks (debugging)" OFF)

if(WITH_ASAN AND WITH_TSAN)
  message(FATAL_ERROR "Can't use address-sanitizer along with thread-sanitizer")
endif()
if(WITH_UBSAN AND WITH_TSAN)
  message(FATAL_ERROR "Can't use undefined-behavior-sanitizer along with thread-sanitizer")
endif()
if(WITH_TSAN AND
    "${CMAKE_CXX_COMPILER_ID}" MATCHES "GNU" AND
     ${CMAKE_CXX_COMPILER_VERSION} VERSION_LESS "10.0.0")
  message(FATAL_ERROR "GNU GCC 10.+ is the lowest version that supports thread-sanitizer")
endif()
if(WITH_ASAN)
  add_compile_options(-fsanitize=address)
  add_link_options(-fsanitize=address)
endif()
if(WITH_UBSAN)
  add_compile_options(-fsanitize=undefined)
  add_link_options(-fsanitize=undefined)
endif()
if(WITH_TSAN)
  add_compile_options(-fsanitize=thread)
  add_link_options(-fsanitize=thread)
endif()
if(WITH_EXCEPTION_PROPAGATION)
  add_compile_definitions(PROPAGATE_EXCEPTION)
endif()
if(WITH_ALLOCATOR_DEBUGGING)
  add_compile_definitions(ALLOCATOR_DEBUG_MODE)
endif()

add_compile_definitions(
  ZPT_INSTALL_PREFIX="${CMAKE_INSTALL_PREFIX}"
  ZPT_VERSION="${CMAKE_PROJECT_VERSION}"
)

list(APPEND CMAKE_INSTALL_RPATH
  ${CMAKE_INSTALL_PREFIX}/bin
  ${CMAKE_INSTALL_PREFIX}/lib
  ${CMAKE_INSTALL_PREFIX}/lib64
)
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON)
set(CMAKE_SKIP_INSTALL_RPATH OFF)
set(CMAKE_SKIP_BUILD_RPATH OFF)
set(CMAKE_BUILD_WITH_INSTALL_RPATH OFF)

message("-- Runtime path: ${CMAKE_INSTALL_RPATH}")

add_compile_options(
  -fconcepts-diagnostics-depth=2
  -fno-omit-frame-pointer
  -Wall
  -Wextra
  -pedantic
  -Wno-interference-size
  -Wno-restrict
  -mcx16
)

string(TOLOWER "${CMAKE_BUILD_TYPE}" ZAPATA_BUILD_TYPE)
if(ZAPATA_BUILD_TYPE STREQUAL debug)
  add_compile_options(-O0 -ggdb3)
else()
  add_compile_definitions(NDEBUG)
  add_compile_options(-O3 -fno-omit-frame-pointer -march=native)
endif()

# Make the project's own Find modules (FindMySQLClient) usable from
# subdirectories and installable with the package.
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Modules")

add_subdirectory(bridges/base)
add_subdirectory(bridges/lua)
add_subdirectory(bridges/prolog)
add_subdirectory(common/base)
add_subdirectory(common/catalog)
add_subdirectory(common/config)
add_subdirectory(common/events)
add_subdirectory(common/globals)
add_subdirectory(common/graph)
add_subdirectory(common/lockfree)
add_subdirectory(common/ontology)
add_subdirectory(common/os)
add_subdirectory(common/testing)
add_subdirectory(engines/startup)
add_subdirectory(engines/transport)
add_subdirectory(engines/rest)
add_subdirectory(engines/runtime)
add_subdirectory(generators/ast)
add_subdirectory(generators/rest)
add_subdirectory(io/pipe)
add_subdirectory(io/socket)
add_subdirectory(io/stream)
add_subdirectory(network/identity)
add_subdirectory(network/http)
add_subdirectory(network/local)
add_subdirectory(network/pipe)
add_subdirectory(network/self)
add_subdirectory(network/tcp)
add_subdirectory(network/transport)
add_subdirectory(network/upnp)
add_subdirectory(network/websocket)
add_subdirectory(parsers/functional)
add_subdirectory(parsers/http)
add_subdirectory(parsers/json)
add_subdirectory(parsers/uri)
add_subdirectory(security/oauth2)
add_subdirectory(security/keystore)
add_subdirectory(storage/connector)
add_subdirectory(storage/mysqlx)
add_subdirectory(storage/sqlite)
add_subdirectory(storage/pgsql)
add_subdirectory(network/mqtt)
add_subdirectory(network/amqp)
add_subdirectory(storage/mongodb)
# add_subdirectory(cache/redis)

# ------------------------------------------------------------------------
# CMake package: find_package(zapata)
#
# Modules add their targets to the 'zapata' export set via
# install(TARGETS ... EXPORT zapata). The generated zapataTargets.cmake
# plus the configured zapataConfig.cmake are installed under
# ${CMAKE_INSTALL_LIBDIR}/cmake/zapata.
#
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

configure_package_config_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/zapataConfig.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/zapataConfig.cmake"
  INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/zapata"
)

write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/zapataConfigVersion.cmake"
  VERSION "${PROJECT_VERSION}"
  COMPATIBILITY SameMajorVersion
)

install(FILES
  "${CMAKE_CURRENT_BINARY_DIR}/zapataConfig.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/zapataConfigVersion.cmake"
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Modules/FindMagic.cmake"
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Modules/FindMosquitto.cmake"
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Modules/FindMySQLClient.cmake"
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Modules/FindSystemd.cmake"
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Modules/FindUuid.cmake"
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/zapata"
)

install(EXPORT zapata
  FILE zapataTargets.cmake
  NAMESPACE zapata::
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/zapata"
)

# ------------------------------------------------------------------------
# TARGET: uninstall
#
if(NOT TARGET uninstall)
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/cmake_uninstall.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake"
    IMMEDIATE @ONLY)

  add_custom_target(uninstall
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake)
endif()

# Print flags
if (CMAKE_VERSION VERSION_GREATER_EQUAL "4.5.0")
  cmake_language(PRINT_VARIABLES NAMED
    CMAKE_GENERATOR
    CMAKE_C_COMPILER
    CMAKE_CXX_COMPILER
    CMAKE_CXX_COMPILER_VERSION
    CMAKE_BUILD_TYPE
    CMAKE_CXX_FLAGS
    CMAKE_C_FLAGS
    CMAKE_CXX_LINK_FLAGS
    WITH_ASAN
    WITH_UBSAN
    WITH_EXCEPTION_PROPAGATION
    WITH_ALLOCATOR_DEBUGGING)
endif()
