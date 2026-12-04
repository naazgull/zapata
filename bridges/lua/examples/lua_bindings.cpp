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

#include <zapata/lua.h>
#include <zapata/lua/bindings/functional.h>
#include <zapata/lua/bindings/http.h>
#include <zapata/lua/bindings/json.h>
#include <zapata/lua/bindings/storage.h>
#include <zapata/lua/bindings/uri.h>
#include <zapata/sqlite.h>

std::string _script = R"lua(
bindings_test = {}

local _failures = 0
local function check(_condition, _label)
    if _condition then
        zpt.log("ok: " .. _label)
    else
        _failures = _failures + 1
        zpt.log("FAIL: " .. _label)
    end
end

-- base bindings
local _config = zpt.config()
check(type(_config) == "table", "zpt.config returns a table")
zpt.set_global("round", "trip")
check(zpt.get_global("round") == "trip", "zpt.set_global / zpt.get_global")

-- json bindings
local _json = zpt.json.parse('{"a":[1,2],"b":"x"}')
check(_json.a[1] == 1 and _json.a[2] == 2 and _json.b == "x", "zpt.json.parse")
local _json_str = zpt.json.stringify(_json)
check(type(_json_str) == "string", "zpt.json.stringify returns a string")
local _json2 = zpt.json.parse(_json_str)
check(_json2.a[2] == 2 and _json2.b == "x", "zpt.json round trip")

-- uri bindings
local _uri = zpt.uri.parse("https://api.example.com:8080/v1/users?limit=10")
check(_uri.scheme == "https" and _uri.domain == "api.example.com" and _uri.port == 8080,
      "zpt.uri.parse")
local _uri_str = zpt.uri.stringify(_uri)
check(type(_uri_str) == "string", "zpt.uri.stringify returns a string")
local _uri2 = zpt.uri.parse(_uri_str)
check(_uri2.scheme == _uri.scheme and _uri2.domain == _uri.domain and _uri2.port == _uri.port,
      "zpt.uri round trip")

-- http bindings
local _request = zpt.http.parse("GET /a/b?x=1 HTTP/1.1\r\nHost: localhost\r\n\r\n")
check(_request.performative == "GET", "zpt.http.parse request performative")
local _request_str = zpt.http.stringify({ performative = "POST",
                                          uri = "/a/b",
                                          headers = { ["Content-Type"] = "application/json" },
                                          body = { ok = true } })
check(type(_request_str) == "string", "zpt.http.stringify request returns a string")
local _reply = zpt.http.parse("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n")
check(_reply.status == 200, "zpt.http.parse reply status")
local _reply_str = zpt.http.stringify({ status = 404, headers = {}, body = {} })
check(type(_reply_str) == "string", "zpt.http.stringify reply returns a string")
local _request2 = zpt.http.parse(_request_str)
check(_request2.performative == "POST", "zpt.http round trip")

-- functional bindings
local _function = zpt.functional.parse("gt(integer(0,2),float(1,2,3))")
check(_function.functor == "gt", "zpt.functional.parse functor")
local _function_str = zpt.functional.stringify(_function)
check(_function_str == "gt(integer(0,2),float(1,2,3))",
      "zpt.functional.stringify round trip: " .. _function_str)

-- storage bindings over sqlite
local _storage_config = { storage = { order = { "sqlite" }, sqlite = { path = "/tmp" } } }
os.remove("/tmp/zpt_lua_bindings")
local _connection = zpt.storage.connect(_storage_config, "sqlite")
local _session = _connection:session()
local _database = _session:database("zpt_lua_bindings")
check(_session:is_open(), "zpt.storage session is open")
_database:sql(
  "create table if not exists zpt_lua_bindings (_id varchar primary key, name varchar, qty integer)")
local _collection = _database:collection("zpt_lua_bindings")
_collection:add({ name = "widget", qty = 3 }):execute()
_collection:add({ name = "gadget", qty = 7 }):execute()
check(_collection:count() == 2,
      "zpt.storage add / count (got " .. tostring(_collection:count()) .. ")")
local _documents =
  _collection:find({ qty = 3 }):fields({ "name", "qty" }):sort("qty", false):limit(5):execute():fetch()
check(#_documents == 1 and _documents[1].name == "widget", "zpt.storage find chain / fetch")
_collection:modify({ name = "widget" }):set("qty", 5):execute()
check(_collection:count("qty = 5") == 1, "zpt.storage modify / set")
_collection:remove({ name = "gadget" }):execute()
check(_collection:count() == 1, "zpt.storage remove")
_database:sql("drop table zpt_lua_bindings")
_connection:close()
os.remove("/tmp/zpt_lua_bindings")

zpt.set_global("bindings_test_failures", _failures)
return bindings_test
)lua";

auto main(int, char**) -> int {
    zpt::log_lvl = 9;
    zpt::register_connector("sqlite", zpt::make_connection<zpt::storage::sqlite::connection>);

    zpt::lua::bridge _bridge;
    _bridge //
      .add_module(zpt::lua::register_bindings, { "module", "zpt" })
      .add_module(zpt::lua::bindings::storage::register_bindings, { "module", "zpt.storage" })
      .add_module(zpt::lua::bindings::json::register_bindings, { "module", "zpt.json" })
      .add_module(zpt::lua::bindings::uri::register_bindings, { "module", "zpt.uri" })
      .add_module(zpt::lua::bindings::http::register_bindings, { "module", "zpt.http" })
      .add_module(zpt::lua::bindings::functional::register_bindings,
                  { "module", "zpt.functional" });

    std::filesystem::path _module =
      std::filesystem::temp_directory_path() / "zapata_test_lua_bindings.lua";
    std::ofstream _ofs;
    _ofs.open(_module);
    _ofs << _script << std::flush;
    _ofs.close();
    _bridge.add_module(_module.string(), { "module", "bindings_test" });

    auto& _globals = zpt::LUA_GLOBALS();
    std::shared_lock _guard{ _globals.mutex() };
    auto _failures =
      static_cast<size_t>(static_cast<double>((*_globals)("bindings_test_failures")));
    _guard.unlock();
    zlog("Lua bindings test failures: " << _failures, zpt::info);
    return _failures == 0 ? 0 : 1;
}
