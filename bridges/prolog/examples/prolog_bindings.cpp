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

#include <iostream>
#include <zapata/prolog.h>
#include <zapata/prolog/bindings.h>
#include <zapata/prolog/bindings/functional.h>
#include <zapata/prolog/bindings/http.h>
#include <zapata/prolog/bindings/json.h>
#include <zapata/prolog/bindings/storage.h>
#include <zapata/prolog/bindings/uri.h>
#include <zapata/sqlite.h>

/**
 * @brief Runs one goal as a check: `(Goal) -> true ; false` collected via findall.
 * @param _bridge The Prolog bridge to run the goal on.
 * @param _goal Prolog source of the goal to prove.
 * @param _label Human-readable check label for the log.
 * @param _failures Failure counter incremented when the goal doesn't hold.
 * @return void
 */
auto check(zpt::prolog::bridge& _bridge,
           std::string const& _goal,
           std::string const& _label,
           size_t& _failures) -> void {
    auto _result = _bridge.call(
      zpt::prolog::term{ std::format("(({}) -> _chk_r = true ; _chk_r = false), _chk_r", _goal) });
    auto _first = _result(0);
    auto _ok = _result->is_array() && _result->size() == 1 &&
               ((_first->is_bool() && _first->boolean()) ||
                (_first->is_string() && _first->string() == "true"));
    if (_ok) { std::cerr << "ok: " << _label << std::endl; }
    else {
        ++_failures;
        std::cerr << "FAIL: " << _label << std::endl;
    }
}

auto main(int _argc, char** _argv) -> int {
    zpt::register_connector("sqlite", zpt::make_connection<zpt::storage::sqlite::connection>);

    auto& _bridge = zpt::PROLOG_BRIDGE(std::string{ _argv[0] });
    zpt::prolog::bindings::register_bindings();
    zpt::prolog::bindings::storage::register_bindings();
    zpt::prolog::bindings::json::register_bindings();
    zpt::prolog::bindings::uri::register_bindings();
    zpt::prolog::bindings::http::register_bindings();
    zpt::prolog::bindings::functional::register_bindings();

    size_t _failures{ 0 };

    // base bindings
    ::check(_bridge, "zpt_config(_c)", "zpt_config/1", _failures);
    ::check(_bridge,
            R"pl(zpt_global("round", "trip"), zpt_global("round", _v), _v == "trip")pl",
            "zpt_global/2 set and get",
            _failures);

    // json bindings
    ::check(_bridge,
            R"pl(zpt_json_parse("{\"a\":1,\"b\":[2,3]}", _j),)pl"
            R"pl( zpt_json_stringify(_j, _s), zpt_json_parse(_s, _j2), _j == _j2)pl",
            "zpt_json_parse/2 and zpt_json_stringify/2 round trip",
            _failures);

    // uri bindings
    ::check(_bridge,
            R"pl(zpt_uri_parse("https://api.example.com:8080/v1/users?limit=10", _u),)pl"
            R"pl( zpt_uri_stringify(_u, _s), zpt_uri_parse(_s, _u2), _u == _u2)pl",
            "zpt_uri_parse/2 and zpt_uri_stringify/2 round trip",
            _failures);

    // http bindings
    ::check(_bridge,
            R"pl(zpt_http_parse("GET /a/b?x=1 HTTP/1.1\r\nHost: localhost\r\n)pl"
            R"pl(Content-Length: 0\r\n\r\n", _r),)pl"
            R"pl( zpt_http_stringify(_r, _s), zpt_http_parse(_s, _r2),)pl"
            R"pl( zpt_http_stringify(_r2, _s2), _s == _s2)pl",
            "zpt_http_parse/2 and zpt_http_stringify/2 request round trip",
            _failures);
    ::check(_bridge,
            R"pl(zpt_http_parse("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n", _p),)pl"
            R"pl( zpt_http_stringify(_p, _ps), zpt_http_parse(_ps, _p2), _p == _p2)pl",
            "zpt_http_parse/2 and zpt_http_stringify/2 reply round trip",
            _failures);
    ::check(_bridge,
            R"pl(zpt_http_stringify((performative:"POST", uri:"/a/b",)pl"
            R"pl( headers:('Content-Type':"application/json"), body:(ok:true)), _rs),)pl"
            R"pl( string_length(_rs, _l), _l > 0)pl",
            "zpt_http_stringify/2 from a hand-built message",
            _failures);

    // functional bindings
    ::check(_bridge,
            R"pl(zpt_functional_parse("gt(integer(0,2),float(1,2,3))", _f),)pl"
            R"pl( zpt_functional_stringify(_f, _s), _s == "gt(integer(0,2),float(1,2,3))")pl",
            "zpt_functional_parse/2 and zpt_functional_stringify/2 round trip",
            _failures);

    // storage bindings over sqlite
    ::check(_bridge,
            R"pl(zpt_storage_connect(storage:(sqlite:(path:"/tmp"), order:["sqlite"]),)pl"
            R"pl( "sqlite", _c),)pl"
            R"pl( zpt_storage_session(_c, _s),)pl"
            R"pl( zpt_storage_database(_s, "zpt_prolog_bindings", _d),)pl"
            R"pl( zpt_storage_is_open(_s),)pl"
            R"pl( zpt_storage_sql(_d, "create table if not exists zpt_prolog_bindings)pl"
            R"pl( (_id varchar primary key, name varchar, qty integer)", _r1),)pl"
            R"pl( zpt_storage_collection(_d, "zpt_prolog_bindings", _k),)pl"
            R"pl( zpt_storage_add(_k, (name:"widget", qty:3), _a1),)pl"
            R"pl( zpt_storage_execute(_a1, _e1),)pl"
            R"pl( zpt_storage_add(_k, (name:"gadget", qty:7), _a2),)pl"
            R"pl( zpt_storage_execute(_a2, _e2),)pl"
            R"pl( zpt_storage_count(_k, _n), _n == 2)pl",
            "zpt_storage connect / session / database / add / count",
            _failures);
    ::check(_bridge,
            R"pl(zpt_storage_connect(storage:(sqlite:(path:"/tmp"), order:["sqlite"]),)pl"
            R"pl( "sqlite", _c),)pl"
            R"pl( zpt_storage_session(_c, _s),)pl"
            R"pl( zpt_storage_database(_s, "zpt_prolog_bindings", _d),)pl"
            R"pl( zpt_storage_collection(_d, "zpt_prolog_bindings", _k),)pl"
            R"pl( zpt_storage_find(_k, qty:3, _f0),)pl"
            R"pl( zpt_storage_fields(_f0, ["name", "qty"], _f1),)pl"
            R"pl( zpt_storage_sort(_f1, "qty", true, _f2),)pl"
            R"pl( zpt_storage_limit(_f2, 5, _f3),)pl"
            R"pl( zpt_storage_execute(_f3, _r2),)pl"
            R"pl( zpt_storage_fetch(_r2, _docs), _docs = [_])pl",
            "zpt_storage find chain / fetch",
            _failures);
    ::check(_bridge,
            R"pl(zpt_storage_connect(storage:(sqlite:(path:"/tmp"), order:["sqlite"]),)pl"
            R"pl( "sqlite", _c),)pl"
            R"pl( zpt_storage_session(_c, _s),)pl"
            R"pl( zpt_storage_database(_s, "zpt_prolog_bindings", _d),)pl"
            R"pl( zpt_storage_collection(_d, "zpt_prolog_bindings", _k),)pl"
            R"pl( zpt_storage_modify(_k, name:"widget", _m0),)pl"
            R"pl( zpt_storage_set(_m0, "qty", 5, _m1),)pl"
            R"pl( zpt_storage_execute(_m1, _e3),)pl"
            R"pl( zpt_storage_count(_k, "qty = 5", _c5), _c5 == 1,)pl"
            R"pl( zpt_storage_remove(_k, name:"gadget", _rm),)pl"
            R"pl( zpt_storage_execute(_rm, _e4),)pl"
            R"pl( zpt_storage_count(_k, _n2), _n2 == 1,)pl"
            R"pl( zpt_storage_sql(_d, "drop table zpt_prolog_bindings", _r3),)pl"
            R"pl( zpt_storage_close(_c))pl",
            "zpt_storage modify / set / remove / drop",
            _failures);

    std::error_code _ignored;
    std::filesystem::remove("/tmp/zpt_prolog_bindings", _ignored);

    std::cerr << "Prolog bindings test failures: " << _failures << std::endl;
    return _failures == 0 ? 0 : 1;
}
