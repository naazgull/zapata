#pragma once

#include <zapata/lua/lua.h>

namespace zpt {
namespace lua {
namespace bindings {
/**
 * @brief Lua bindings for the URI parser.
 */
namespace uri {

/**
 * @brief Parses the URI string at stack slot 1 and pushes the decomposed URI.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack.
 * @throws std::runtime_error if the input is not a valid URI.
 */
auto parse(lua_State* _state) -> int;
/**
 * @brief Serializes the decomposed URI at stack slot 1 and pushes the URI string.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack.
 */
auto stringify(lua_State* _state) -> int;

/**
 * @brief Registers the `zpt.uri` Lua module.
 * @param _state The Lua state to register the module on.
 * @return void
 */
auto register_bindings(lua_State* _state) -> void;
} // namespace uri
} // namespace bindings
} // namespace lua
} // namespace zpt
