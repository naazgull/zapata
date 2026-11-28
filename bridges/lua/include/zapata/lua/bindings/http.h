#pragma once

#include <zapata/lua/lua.h>

namespace zpt {
namespace lua {
namespace bindings {
/**
 * @brief Lua bindings for the HTTP parser.
 */
namespace http {

/**
 * @brief Parses the HTTP message string at stack slot 1 and pushes its table form.
 *
 * Strings starting with `HTTP/` parse as replies (`status`, `version`,
 * `headers`, `body`); anything else parses as a request (`performative`,
 * `uri`, `version`, `headers`, `body`).
 *
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack.
 * @throws std::runtime_error if the input is not a valid HTTP message.
 */
auto parse(lua_State* _state) -> int;
/**
 * @brief Serializes the message table at stack slot 1 and pushes the HTTP string.
 *
 * A table carrying `status` serializes as a reply; otherwise `performative`
 * is required and the table serializes as a request.
 *
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack.
 */
auto stringify(lua_State* _state) -> int;

/**
 * @brief Registers the `zpt.http` Lua module.
 * @param _state The Lua state to register the module on.
 * @return void
 */
auto register_bindings(lua_State* _state) -> void;
} // namespace http
} // namespace bindings
} // namespace lua
} // namespace zpt
