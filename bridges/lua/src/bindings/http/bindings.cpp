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

#include <zapata/http.h>
#include <zapata/lua/bindings/http.h>
#include <zapata/uri/uri.h>

namespace {
auto to_json_arg(lua_State* _state, int _index) -> zpt::json {
    return zpt::LUA_BRIDGE().thread_instance().to_json(_state, _index);
}

auto push_json(lua_State* _state, zpt::json _value) -> void {
    zpt::LUA_BRIDGE().thread_instance().to_object(_value, _state);
}

constexpr size_t _method_table_size =
  sizeof(zpt::http::method_names) / sizeof(zpt::http::method_names[0]);

auto method_for_performative(zpt::performative _performative) -> std::string {
    expect(static_cast<size_t>(_performative) < ::_method_table_size,
           "performative " << _performative << " has no HTTP method name");
    return std::string{ zpt::http::method_names[_performative] };
}

auto performative_for_method(std::string const& _method) -> zpt::performative {
    for (size_t _idx = 0; _idx != ::_method_table_size; ++_idx) {
        if (_method == zpt::http::method_names[_idx]) {
            return static_cast<zpt::performative>(_idx);
        }
    }
    expect(false, "`" << _method << "` isn't a known HTTP method");
    return zpt::Get;
}

luaL_Reg _module_functions[] = { { "parse", zpt::lua::bindings::http::parse },
                                 { "stringify", zpt::lua::bindings::http::stringify },
                                 { nullptr, nullptr } };
} // namespace

auto zpt::lua::bindings::http::parse(lua_State* _state) -> int {
    expect(lua_isstring(_state, 1) != 0, "1st parameter of `zpt.http.parse` isn't a string");
    auto _raw = std::string{ lua_tostring(_state, 1) };

    if (_raw.find("HTTP/") == 0) {
        zpt::http::basic_reply _reply;
        _reply.from_string(_raw);
        ::push_json(_state,
                    { "status", //
                      _reply.status(),
                      "version",
                      _reply.version(),
                      "headers",
                      _reply.headers(),
                      "body",
                      _reply.body() });
        return 1;
    }

    zpt::http::basic_request _request;
    _request.from_string(_raw);
    ::push_json(_state,
                { "performative", //
                  ::method_for_performative(_request.performative()),
                  "uri",
                  _request.uri(),
                  "version",
                  _request.version(),
                  "headers",
                  _request.headers(),
                  "body",
                  _request.body() });
    return 1;
}

auto zpt::lua::bindings::http::stringify(lua_State* _state) -> int {
    auto _args = ::to_json_arg(_state, 1);
    expect(_args->is_object(), "1st parameter of `zpt.http.stringify` isn't an object");

    if (_args("status")->ok()) {
        zpt::http::basic_reply _reply;
        _reply.status(static_cast<zpt::status>(static_cast<double>(_args("status"))));
        if (_args("version")->ok()) { _reply.version(_args("version")->string()); }
        for (auto&& [_, _name, _value] : _args("headers")) {
            _reply.header(_name, static_cast<std::string>(_value));
        }
        _reply.body() = _args("body");
        lua_pushstring(_state, _reply.to_string().data());
        return 1;
    }

    expect(_args("performative")->is_string(),
           "`zpt.http.stringify` needs `performative` when `status` is absent");
    zpt::http::basic_request _request;
    _request.performative(::performative_for_method(_args("performative")->string()));
    if (_args("uri")->ok()) {
        _request.uri(_args("uri")->is_string() ? _args("uri")->string()
                                                : zpt::uri::to_string(_args("uri")));
    }
    if (_args("version")->ok()) { _request.version(_args("version")->string()); }
    for (auto&& [_, _name, _value] : _args("headers")) {
        _request.header(_name, static_cast<std::string>(_value));
    }
    _request.body() = _args("body");
    lua_pushstring(_state, _request.to_string().data());
    return 1;
}

auto zpt::lua::bindings::http::register_bindings(lua_State* _state) -> void {
    lua_getglobal(_state, "zpt");
    if (lua_type(_state, -1) != LUA_TTABLE) {
        lua_pop(_state, 1);
        lua_newtable(_state);
        lua_pushvalue(_state, -1);
        lua_setglobal(_state, "zpt");
    }
    lua_newtable(_state);
    luaL_setfuncs(_state, ::_module_functions, 0);
    lua_setfield(_state, -2, "http");
    lua_pop(_state, 1);
}
