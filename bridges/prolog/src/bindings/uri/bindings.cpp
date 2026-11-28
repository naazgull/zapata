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
#include <zapata/prolog/bindings/uri.h>
#include <zapata/uri/uri.h>

namespace {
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

/**
 * @brief Parses the URI string in the first parameter into the second.
 */
auto parse(term_t _in_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    expect(PL_term_type(_in_pl) != PL_VARIABLE,
           "`zpt_uri_parse`'s first parameter must NOT be a variable");
    expect(PL_term_type(_out_pl) == PL_VARIABLE,
           "`zpt_uri_parse`'s second parameter must be a variable");
    return ::unify_json(_out_pl, zpt::uri::parse(::string_of(_in_pl)));
}

/**
 * @brief Serializes the decomposed URI in the first parameter into the second.
 * @param _in_pl The Prolog term holding the decomposed URI.
 * @param _out_pl The Prolog term to store the URI string.
 * @return foreign_t 1 on success, throws exception on error
 */
auto stringify(term_t _in_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    expect(PL_term_type(_in_pl) != PL_VARIABLE,
           "`zpt_uri_stringify`'s first parameter must NOT be a variable");
    expect(PL_term_type(_out_pl) == PL_VARIABLE,
           "`zpt_uri_stringify`'s second parameter must be a variable");
    auto _uri = ::json_of(_in_pl);
    expect(_uri->is_object(), "`zpt_uri_stringify`'s first parameter must be a compound");
    for (auto _key : { "is_relative", "is_wildcard" }) {
        if (_uri(_key)->is_string()) {
            auto _value = _uri(_key)->string();
            if (_value == "true" || _value == "false") {
                _uri[_key] = zpt::json::boolean(_value == "true");
            }
        }
    }
    return PL_unify_string_chars(_out_pl, zpt::uri::to_string(_uri).data());
}
} // namespace

/**
 * @brief Registers the `zpt_uri_*` foreign predicates with the SWI-Prolog engine.
 * @return void
 */
auto zpt::prolog::bindings::uri::register_bindings() -> void {
    PL_register_foreign("zpt_uri_parse", 2, (void*)::parse, 0);
    PL_register_foreign("zpt_uri_stringify", 2, (void*)::stringify, 0);
}

/**
 * @brief SWI-Prolog library initializer for the URI predicates.
 *
 * Entry point for SWI's own loader: `use_foreign_library` on this library calls
 * this function, which delegates to `zpt::prolog::bindings::uri::register_bindings`.
 *
 * @return install_t SWI-Prolog install_t handle
 */
extern "C" auto install_libzapata_bridge_prolog_bindings_uri() -> install_t {
    zpt::prolog::bindings::uri::register_bindings();
}
