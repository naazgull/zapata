add_library(zapata-bridge-lua-bindings-base-plugin SHARED)
add_dependencies(zapata-bridge-lua-bindings-base-plugin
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
)
target_sources(zapata-bridge-lua-bindings-base-plugin
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/bindings.cpp
)
target_include_directories(zapata-bridge-lua-bindings-base-plugin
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
)
target_link_libraries(zapata-bridge-lua-bindings-base-plugin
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
set_target_properties(zapata-bridge-lua-bindings-base-plugin
  PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    COMPILE_FLAGS "${ZAPATA_COMPILE_FLAGS} -fPIC"
    LINK_FLAGS "${ZAPATA_LINK_FLAGS} -shared"
)

include(GNUInstallDirs)
install(TARGETS zapata-bridge-lua-bindings-base-plugin
  LIBRARY
    DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
