add_library(zapata-bridge-lua-bindings-uri-plugin SHARED)
add_dependencies(zapata-bridge-lua-bindings-uri-plugin
  zapata-base
  zapata-bridge-base
  zapata-bridge-lua
  zapata-engine-startup
  zapata-parser-json
  zapata-parser-uri
)
target_sources(zapata-bridge-lua-bindings-uri-plugin
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/plugin.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/bindings.cpp
)
target_include_directories(zapata-bridge-lua-bindings-uri-plugin
  PRIVATE
    zapata-base
    zapata-bridge-base
    zapata-bridge-lua
    zapata-engine-startup
    zapata-parser-json
    zapata-parser-uri
    ${BRIDGE_LUA_INCLUDE_DIR}
)
target_link_libraries(zapata-bridge-lua-bindings-uri-plugin
  PUBLIC
    zapata-base
    zapata-bridge-base
    zapata-bridge-lua
    zapata-engine-startup
    zapata-parser-json
    zapata-parser-uri
    Lua::Lua
)
set_target_properties(zapata-bridge-lua-bindings-uri-plugin
  PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    COMPILE_FLAGS "${ZAPATA_COMPILE_FLAGS} -fPIC"
    LINK_FLAGS "${ZAPATA_LINK_FLAGS} -shared"
)

include(GNUInstallDirs)
install(TARGETS zapata-bridge-lua-bindings-uri-plugin
  LIBRARY
    DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
