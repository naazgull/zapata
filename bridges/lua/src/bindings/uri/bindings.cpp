/*
  This is free and unencumbered software released into the public domain.

  Anyone is free to copy, modify, publish, use, compile, sell, or distribute
  this software, either in source code form or as a compiled binary, for any
  purpose, commercial or non-commercial, and by any means.

  In jurisdictions that recognize copyright laws, the author or authors of this
  software dedicate any and all copyright interest in the software to the public
  domain. We make this dedication for the benefit of the public at large and to
  the detriment of our heirs and successors. We intend this dedication to be an
  overt act of relinquishment in perpetuity of all present and future rights to
  this software under copyright law.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
  ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
  WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/

#include <zapata/lua/bindings/uri.h>
#include <zapata/uri/uri.h>

namespace {
auto to_json_arg(lua_State* _state, int _index) -> zpt::json {
    return zpt::LUA_BRIDGE().thread_instance().to_json(_state, _index);
}

auto push_json(lua_State* _state, zpt::json _value) -> void {
    zpt::LUA_BRIDGE().thread_instance().to_object(_value, _state);
}

luaL_Reg _module_functions[] = { { "parse", zpt::lua::bindings::uri::parse },
                                 { "stringify", zpt::lua::bindings::uri::stringify },
                                 { nullptr, nullptr } };
} // namespace

auto zpt::lua::bindings::uri::parse(lua_State* _state) -> int {
    expect(lua_isstring(_state, 1) != 0, "1st parameter of `zpt.uri.parse` isn't a string");
    ::push_json(_state, zpt::uri::parse(std::string{ lua_tostring(_state, 1) }));
    return 1;
}

auto zpt::lua::bindings::uri::stringify(lua_State* _state) -> int {
    auto _uri = ::to_json_arg(_state, 1);
    expect(_uri->is_object(), "1st parameter of `zpt.uri.stringify` isn't an object");
    lua_pushstring(_state, zpt::uri::to_string(_uri).data());
    return 1;
}

auto zpt::lua::bindings::uri::register_bindings(lua_State* _state) -> void {
    lua_getglobal(_state, "zpt");
    if (lua_type(_state, -1) != LUA_TTABLE) {
        lua_pop(_state, 1);
        lua_newtable(_state);
        lua_pushvalue(_state, -1);
        lua_setglobal(_state, "zpt");
    }
    lua_newtable(_state);
    luaL_setfuncs(_state, ::_module_functions, 0);
    lua_setfield(_state, -2, "uri");
    lua_pop(_state, 1);
}
