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

#include <SWI-Prolog.h>
#include <zapata/http.h>
#include <zapata/prolog/bindings/http.h>
#include <zapata/uri/uri.h>

namespace {
constexpr size_t _method_table_size =
  sizeof(zpt::http::method_names) / sizeof(zpt::http::method_names[0]);

auto json_of(term_t _term) -> zpt::json { return zpt::prolog::to_json(_term); }

auto string_of(term_t _term) -> std::string {
    auto _value = zpt::prolog::to_json(_term);
    expect(_value->is_string(), "parameter must be a string or atom");
    return _value->string();
}

auto unify_json(term_t _term, zpt::json _value) -> foreign_t {
    auto _out = zpt::prolog::to_object(_value);
    return PL_unify_term(_term, PL_TERM, *_out);
}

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

/**
 * @brief Parses the HTTP message string in the first parameter into the second.
 *
 * Strings starting with `HTTP/` parse as replies; anything else as requests.
 */
auto parse(term_t _in_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    expect(PL_term_type(_in_pl) != PL_VARIABLE,
           "`zpt_http_parse`'s first parameter must NOT be a variable");
    expect(PL_term_type(_out_pl) == PL_VARIABLE,
           "`zpt_http_parse`'s second parameter must be a variable");
    auto _raw = ::string_of(_in_pl);

    if (_raw.find("HTTP/") == 0) {
        zpt::http::basic_reply _reply;
        _reply.from_string(_raw);
        return ::unify_json(_out_pl,
                            { "status", //
                              _reply.status(),
                              "version",
                              _reply.version(),
                              "headers",
                              _reply.headers(),
                              "body",
                              _reply.body() });
    }

    zpt::http::basic_request _request;
    _request.from_string(_raw);
    return ::unify_json(_out_pl,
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
}

/**
 * @brief Serializes the message compound in the first parameter into the second.
 *
 * A compound carrying `status` serializes as a reply; otherwise `performative`
 * is required and the compound serializes as a request.
 */
auto stringify(term_t _in_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    expect(PL_term_type(_in_pl) != PL_VARIABLE,
           "`zpt_http_stringify`'s first parameter must NOT be a variable");
    expect(PL_term_type(_out_pl) == PL_VARIABLE,
           "`zpt_http_stringify`'s second parameter must be a variable");
    auto _args = ::json_of(_in_pl);
    expect(_args->is_object(), "`zpt_http_stringify`'s first parameter must be a compound");

    if (_args("status")->ok()) {
        zpt::http::basic_reply _reply;
        _reply.status(static_cast<zpt::status>(_args("status")->integer()));
        if (_args("version")->ok()) { _reply.version(_args("version")->string()); }
        for (auto&& [_, _name, _value] : _args("headers")) {
            _reply.header(_name, static_cast<std::string>(_value));
        }
        _reply.body() = _args("body");
        return PL_unify_string_chars(_out_pl, _reply.to_string().data());
    }

    expect(_args("performative")->is_string(),
           "`zpt_http_stringify` needs `performative` when `status` is absent");
    zpt::http::basic_request _request;
    _request.performative(::performative_for_method(_args("performative")->string()));
    if (_args("uri")->ok()) {
        if (_args("uri")->is_string()) { _request.uri(_args("uri")->string()); }
        else {
            auto _uri = _args("uri");
            for (auto _key : { "is_relative", "is_wildcard" }) {
                if (_uri(_key)->is_string()) {
                    auto _value = _uri(_key)->string();
                    if (_value == "true" || _value == "false") {
                        _uri[_key] = zpt::json::boolean(_value == "true");
                    }
                }
            }
            _request.uri(zpt::uri::to_string(_uri));
        }
    }
    if (_args("version")->ok()) { _request.version(_args("version")->string()); }
    for (auto&& [_, _name, _value] : _args("headers")) {
        _request.header(_name, static_cast<std::string>(_value));
    }
    _request.body() = _args("body");
    return PL_unify_string_chars(_out_pl, _request.to_string().data());
}
} // namespace

/**
 * @brief Registers the `zpt_http_*` foreign predicates with the SWI-Prolog engine.
 * @return void
 */
auto zpt::prolog::bindings::http::register_bindings() -> void {
    PL_register_foreign("zpt_http_parse", 2, (void*)::parse, 0);
    PL_register_foreign("zpt_http_stringify", 2, (void*)::stringify, 0);
}

/**
 * @brief SWI-Prolog library initializer for the HTTP predicates.
 *
 * Entry point for SWI's own loader: `use_foreign_library` on this library calls
 * this function, which delegates to `zpt::prolog::bindings::http::register_bindings`.
 *
 * @return install_t SWI-Prolog install_t handle
 */
extern "C" auto install_libzapata_bridge_prolog_bindings_http() -> install_t {
    zpt::prolog::bindings::http::register_bindings();
}
