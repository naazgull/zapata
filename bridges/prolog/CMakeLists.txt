set(BRIDGE_PROLOG_INCLUDE_DIR
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

find_package(SWIPL QUIET)

if(NOT SWIPL_FOUND)
  message(STATUS "zapata-bridge-prolog skipped: SWI-Prolog not found")
  return()
endif()

add_library(zapata-bridge-prolog SHARED)
add_dependencies(zapata-bridge-prolog
  zapata-base
  zapata-parser-json
  zapata-bridge-base
)
target_sources(zapata-bridge-prolog
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/helpers.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/prolog.cpp
)
target_include_directories(zapata-bridge-prolog
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    swipl::libswipl
    ${BRIDGE_PROLOG_INCLUDE_DIR}
  INTERFACE
    $<BUILD_INTERFACE:${BRIDGE_PROLOG_INCLUDE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_compile_definitions(zapata-bridge-prolog PRIVATE SWICPP=1)
target_link_libraries(zapata-bridge-prolog
  PUBLIC
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    swipl::libswipl
)
set_target_properties(zapata-bridge-prolog
  PROPERTIES
    EXPORT_NAME bridge-prolog
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    COMPILE_FLAGS "${ZAPATA_COMPILE_FLAGS} -fPIC"
    LINK_FLAGS "${ZAPATA_LINK_FLAGS} -shared"
    LIBRARIES ${CMAKE_CURRENT_BINARY_DIR}/libzapata-bridge-prolog.so
)

add_library(zapata-bridge-prolog-plugin SHARED)
add_dependencies(zapata-bridge-prolog-plugin
  zapata-base
  zapata-bridge-base
  zapata-bridge-prolog
  zapata-engine-startup
  zapata-events
  zapata-parser-json
  zapata-runtime
)
target_sources(zapata-bridge-prolog-plugin
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/plugin.cpp
)
target_include_directories(zapata-bridge-prolog-plugin
  PRIVATE
    zapata-base
    zapata-bridge-base
    zapata-bridge-prolog
    zapata-engine-startup
    zapata-events
    zapata-globals
    zapata-lockfree
    zapata-parser-json
    zapata-runtime
    ${BRIDGE_PROLOG_INCLUDE_DIR}
  INTERFACE
    $<BUILD_INTERFACE:${BRIDGE_PROLOG_INCLUDE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(zapata-bridge-prolog-plugin
  PUBLIC
    zapata-base
    zapata-bridge-base
    zapata-bridge-prolog
    zapata-events
    zapata-engine-startup
    zapata-lockfree
    zapata-parser-json
    zapata-runtime
    swipl::libswipl
)
set_target_properties(zapata-bridge-prolog-plugin
  PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    COMPILE_FLAGS "${ZAPATA_COMPILE_FLAGS} -fPIC"
    LINK_FLAGS "${ZAPATA_LINK_FLAGS} -shared"
)

include(GNUInstallDirs)
install(TARGETS zapata-bridge-prolog
  EXPORT zapata
  LIBRARY
    DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(TARGETS zapata-bridge-prolog-plugin
  LIBRARY
    DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(DIRECTORY ${BRIDGE_PROLOG_INCLUDE_DIR}/zapata
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  FILES_MATCHING PATTERN "*.h"
)

add_executable(zapata_example_bridge_prolog)
add_dependencies(zapata_example_bridge_prolog
  zapata-base
  zapata-parser-json
  zapata-bridge-base
  zapata-bridge-prolog
)
target_sources(zapata_example_bridge_prolog
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/examples/prolog_bridge.cpp
)
target_include_directories(zapata_example_bridge_prolog
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    zapata-bridge-prolog
    ${BRIDGE_PROLOG_INCLUDE_DIR}
)
target_link_libraries(zapata_example_bridge_prolog
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    zapata-bridge-prolog
    swipl::libswipl
)
set_target_properties(zapata_example_bridge_prolog
  PROPERTIES
    COMPILE_FLAGS "${ZAPATA_COMPILE_FLAGS}"
    LINK_FLAGS "${ZAPATA_LINK_FLAGS}"
)

add_executable(zapata_example_integration_prolog)
add_dependencies(zapata_example_integration_prolog
  zapata-base
  zapata-parser-json
  zapata-bridge-base
  zapata-bridge-prolog
)
target_sources(zapata_example_integration_prolog
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/examples/prolog_integration.cpp
)
target_include_directories(zapata_example_integration_prolog
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    zapata-bridge-prolog
    ${BRIDGE_PROLOG_INCLUDE_DIR}
)
target_link_libraries(zapata_example_integration_prolog
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    zapata-bridge-prolog
    swipl::libswipl
)
set_target_properties(zapata_example_integration_prolog
  PROPERTIES
    COMPILE_FLAGS "${ZAPATA_COMPILE_FLAGS}"
    LINK_FLAGS "${ZAPATA_LINK_FLAGS}"
)

add_subdirectory(src/bindings/base)
add_subdirectory(src/bindings/storage)
add_subdirectory(src/bindings/json)
add_subdirectory(src/bindings/http)
add_subdirectory(src/bindings/uri)
add_subdirectory(src/bindings/functional)

add_executable(zapata_example_bridge_prolog_bindings)
add_dependencies(zapata_example_bridge_prolog_bindings
  zapata-base
  zapata-parser-json
  zapata-bridge-base
  zapata-bridge-prolog
  zapata-bridge-prolog-bindings-base-plugin
  zapata-bridge-prolog-bindings-functional-plugin
  zapata-bridge-prolog-bindings-http-plugin
  zapata-bridge-prolog-bindings-json-plugin
  zapata-bridge-prolog-bindings-storage-plugin
  zapata-bridge-prolog-bindings-uri-plugin
  zapata-storage-connector
  zapata-storage-sqlite
)
target_sources(zapata_example_bridge_prolog_bindings
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/examples/prolog_bindings.cpp
)
target_include_directories(zapata_example_bridge_prolog_bindings
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    zapata-bridge-prolog
    zapata-bridge-prolog-bindings-base-plugin
    zapata-bridge-prolog-bindings-functional-plugin
    zapata-bridge-prolog-bindings-http-plugin
    zapata-bridge-prolog-bindings-json-plugin
    zapata-bridge-prolog-bindings-storage-plugin
    zapata-bridge-prolog-bindings-uri-plugin
    zapata-storage-connector
    zapata-storage-sqlite
    swipl::libswipl
    ${BRIDGE_PROLOG_INCLUDE_DIR}
)
target_link_libraries(zapata_example_bridge_prolog_bindings
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    zapata-bridge-prolog
    zapata-bridge-prolog-bindings-base-plugin
    zapata-bridge-prolog-bindings-functional-plugin
    zapata-bridge-prolog-bindings-http-plugin
    zapata-bridge-prolog-bindings-json-plugin
    zapata-bridge-prolog-bindings-storage-plugin
    zapata-bridge-prolog-bindings-uri-plugin
    zapata-storage-connector
    zapata-storage-sqlite
    swipl::libswipl
)
set_target_properties(zapata_example_bridge_prolog_bindings
  PROPERTIES
    COMPILE_FLAGS "${ZAPATA_COMPILE_FLAGS}"
    LINK_FLAGS "${ZAPATA_LINK_FLAGS}"
)
