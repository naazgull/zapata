#pragma once

#include <zapata/lua/lua.h>

namespace zpt {
namespace lua {
namespace bindings {
/**
 * @brief Lua bindings for the JSON parser.
 */
namespace json {

/**
 * @brief Parses the JSON string at stack slot 1 and pushes the value.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack.
 * @throws std::runtime_error if the input is not valid JSON.
 */
auto parse(lua_State* _state) -> int;
/**
 * @brief Serializes the value at stack slot 1 and pushes the JSON string.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack.
 */
auto stringify(lua_State* _state) -> int;

/**
 * @brief Registers the `zpt.json` Lua module.
 * @param _state The Lua state to register the module on.
 * @return void
 */
auto register_bindings(lua_State* _state) -> void;
} // namespace json
} // namespace bindings
} // namespace lua
} // namespace zpt
