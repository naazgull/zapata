set(BRIDGE_LUA_INCLUDE_DIR
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

find_package(Lua QUIET)

if(NOT Lua_FOUND)
  message(STATUS "zapata-bridge-lua skipped: Lua not found")
  return()
endif()

if(NOT TARGET Lua::Lua)
  add_library(Lua::Lua INTERFACE IMPORTED)
  set_target_properties(Lua::Lua
    PROPERTIES
      INTERFACE_LINK_LIBRARIES "${LUA_LIBRARIES}"
      INTERFACE_INCLUDE_DIRECTORIES "${LUA_INCLUDE_DIR}"
  )
endif()

include_directories(
  SYSTEM
    ${LUA_INCLUDE_DIR}
)

add_library(zapata-bridge-lua SHARED)
add_dependencies(zapata-bridge-lua
  zapata-base
  zapata-parser-json
  zapata-bridge-base
)
target_sources(zapata-bridge-lua
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lua.cpp
)
target_include_directories(zapata-bridge-lua
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    ${BRIDGE_LUA_INCLUDE_DIR}
  INTERFACE
    $<BUILD_INTERFACE:${BRIDGE_LUA_INCLUDE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(zapata-bridge-lua
  PUBLIC
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    Lua::Lua
)
set_target_properties(zapata-bridge-lua
  PROPERTIES
    EXPORT_NAME bridge-lua
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    COMPILE_FLAGS "${ZAPATA_COMPILE_FLAGS} -fPIC"
    LINK_FLAGS "${ZAPATA_LINK_FLAGS} -shared"
    LIBRARIES ${CMAKE_CURRENT_BINARY_DIR}/libzapata-bridge-lua.so
)

add_library(zapata-bridge-lua-plugin SHARED)
add_dependencies(zapata-bridge-lua-plugin
  zapata-base
  zapata-bridge-base
  zapata-bridge-lua
  zapata-engine-startup
  zapata-engine-rest
  zapata-events
  zapata-net-self
  zapata-parser-json
  zapata-runtime
)
target_sources(zapata-bridge-lua-plugin
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/plugin.cpp
)
target_include_directories(zapata-bridge-lua-plugin
  PRIVATE
    zapata-base
    zapata-bridge-base
    zapata-bridge-lua
    zapata-common-catalog
    zapata-engine-rest
    zapata-engine-startup
    zapata-engine-transport
    zapata-events
    zapata-globals
    zapata-lockfree
    zapata-net-self
    zapata-parser-json
    zapata-runtime
    ${BRIDGE_LUA_INCLUDE_DIR}
  INTERFACE
    $<BUILD_INTERFACE:${BRIDGE_LUA_INCLUDE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(zapata-bridge-lua-plugin
  PUBLIC
    zapata-base
    zapata-bridge-base
    zapata-bridge-lua
    zapata-common-catalog
    zapata-engine-rest
    zapata-engine-startup
    zapata-engine-transport
    zapata-events
    zapata-globals
    zapata-lockfree
    zapata-net-self
    zapata-parser-json
    zapata-runtime
    zapata-storage-sqlite
    Lua::Lua
)
set_target_properties(zapata-bridge-lua-plugin
  PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    COMPILE_FLAGS "${ZAPATA_COMPILE_FLAGS} -fPIC"
    LINK_FLAGS "${ZAPATA_LINK_FLAGS} -shared"
)

include(GNUInstallDirs)
install(TARGETS zapata-bridge-lua
  EXPORT zapata
  LIBRARY
    DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(TARGETS zapata-bridge-lua-plugin
  LIBRARY
    DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(DIRECTORY ${BRIDGE_LUA_INCLUDE_DIR}/zapata
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  FILES_MATCHING PATTERN "*.h"
)

add_executable(zapata_example_bridge_lua)
add_dependencies(zapata_example_bridge_lua
  zapata-base
  zapata-parser-json
  zapata-bridge-base
  zapata-bridge-lua
)
target_sources(zapata_example_bridge_lua
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/examples/lua_bridge.cpp
)
target_include_directories(zapata_example_bridge_lua
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    zapata-bridge-lua
    ${BRIDGE_LUA_INCLUDE_DIR}
)
target_link_libraries(zapata_example_bridge_lua
  PUBLIC
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    zapata-bridge-lua
    ${LUA_LIBRARIES}
)
set_target_properties(zapata_example_bridge_lua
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

add_executable(zapata_example_bridge_lua_bindings)
add_dependencies(zapata_example_bridge_lua_bindings
  zapata-base
  zapata-parser-json
  zapata-bridge-base
  zapata-bridge-lua
  zapata-bridge-lua-bindings-base-plugin
  zapata-bridge-lua-bindings-functional-plugin
  zapata-bridge-lua-bindings-http-plugin
  zapata-bridge-lua-bindings-json-plugin
  zapata-bridge-lua-bindings-storage-plugin
  zapata-bridge-lua-bindings-uri-plugin
  zapata-storage-connector
  zapata-storage-sqlite
)
target_sources(zapata_example_bridge_lua_bindings
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/examples/lua_bindings.cpp
)
target_include_directories(zapata_example_bridge_lua_bindings
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    zapata-bridge-lua
    zapata-bridge-lua-bindings-base-plugin
    zapata-bridge-lua-bindings-functional-plugin
    zapata-bridge-lua-bindings-http-plugin
    zapata-bridge-lua-bindings-json-plugin
    zapata-bridge-lua-bindings-storage-plugin
    zapata-bridge-lua-bindings-uri-plugin
    zapata-storage-connector
    zapata-storage-sqlite
    ${BRIDGE_LUA_INCLUDE_DIR}
)
target_link_libraries(zapata_example_bridge_lua_bindings
  PRIVATE
    zapata-base
    zapata-parser-json
    zapata-bridge-base
    zapata-bridge-lua
    zapata-bridge-lua-bindings-base-plugin
    zapata-bridge-lua-bindings-functional-plugin
    zapata-bridge-lua-bindings-http-plugin
    zapata-bridge-lua-bindings-json-plugin
    zapata-bridge-lua-bindings-storage-plugin
    zapata-bridge-lua-bindings-uri-plugin
    zapata-storage-connector
    zapata-storage-sqlite
    ${LUA_LIBRARIES}
)
set_target_properties(zapata_example_bridge_lua_bindings
  PROPERTIES
    COMPILE_FLAGS "${ZAPATA_COMPILE_FLAGS}"
    LINK_FLAGS "${ZAPATA_LINK_FLAGS}"
)
