#pragma once

#include <zapata/lua/lua.h>

namespace zpt {
namespace lua {
namespace bindings {
/**
 * @brief Lua bindings for the functional expression parser.
 */
namespace functional {

/**
 * @brief Parses the functional expression string at stack slot 1 and pushes its JSON form.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack.
 * @throws zpt::SyntaxErrorException On invalid syntax.
 */
auto parse(lua_State* _state) -> int;
/**
 * @brief Serializes the parsed expression at stack slot 1 and pushes the textual form.
 *
 * Debugging aid: strings are emitted unquoted, so the output is not guaranteed
 * to re-parse into an identical JSON tree.
 *
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack.
 */
auto stringify(lua_State* _state) -> int;

/**
 * @brief Registers the `zpt.functional` Lua module.
 * @param _state The Lua state to register the module on.
 * @return void
 */
auto register_bindings(lua_State* _state) -> void;
} // namespace functional
} // namespace bindings
} // namespace lua
} // namespace zpt
