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
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL THE
  AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
  ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
  WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/

#include <chrono>
#include <fstream>
#include <iostream>
#include <signal.h>
#include <string>
#include <unistd.h>
#include <zapata/json/json.h>
#include <zapata/net/manip.h>
#include <zapata/uri/URIParser.h>
#include <zapata/uri/uri.h>

auto zpt::uri::parse(std::string const& _in, zpt::JSONType _type) -> zpt::json {
    std::istringstream _iss;
    _iss.str(_in);
    return zpt::uri::parse(_iss, _type);
}

auto zpt::uri::parse(std::istream& _in, zpt::JSONType _type) -> zpt::json {
    static thread_local zpt::URIParser _thread_local_parser;
    zpt::json _root = _type == zpt::JSArray ? zpt::json::array() : zpt::json::object();
    _thread_local_parser.switchRoots(_root);
    _thread_local_parser.switchStreams(_in);
    _thread_local_parser.parse();
    if (_type == zpt::JSObject) { _root->object()->pop("__aux"); }
    _thread_local_parser.clear();
    return _root;
}

auto zpt::uri::valid(zpt::json const& _uri) -> bool {
    if (!_uri("domain")->ok() && !_uri("path")->ok() && !_uri("raw_path")->ok() &&
        !_uri("is_wildcard")->ok()) {
        return false;
    }
    if (_uri("domain")->ok() || _uri("options")->ok()) {
        if (!_uri("scheme")->ok()) { return false; }
    }
    if (_uri("scheme")->ok()) {
        if (!(_uri("domain")->ok() || _uri("path")->ok() || _uri("raw_path")->ok() ||
              static_cast<bool>(_uri("is_wildcard")))) {
            return false;
        }
    }
    if (_uri("params")->ok() || _uri("anchor")->ok()) {
        if (!(_uri("domain")->ok() || _uri("path")->ok() || _uri("raw_path")->ok())) {
            return false;
        }
    }
    return true;
}

auto zpt::uri::to_string(zpt::json const& _uri) -> std::string {
    std::ostringstream _oss;
    if (_uri->type() == zpt::JSObject) {
        if (_uri("scheme")->ok()) {
            _oss << _uri("scheme")->string();
            if (_uri("options")->ok()) { _oss << "+" << zpt::join(_uri("options"), "+"); }
            _oss << ":";
        }
        if (_uri("domain")->ok()) {
            _oss << "//";
            if (_uri("user")("name")->ok()) { _oss << _uri("user")("name")->string() << "@"; }
            _oss << _uri("domain")->string();
            if (_uri("port")->ok()) { _oss << ":" << _uri("port"); }
        }
        if (_uri("is_wildcard")->ok() && _uri("is_wildcard")->boolean()) { _oss << "*"; }
        else if (_uri("path")->ok()) {
            if (!_uri("is_relative")->ok() || !_uri("is_relative")->boolean()) { _oss << "/"; }
            auto const& _parts = _uri("path");
            for (size_t _idx = 0; _idx != _parts->size(); ++_idx) {
                auto _s = _parts(_idx)->string();
                if (_s[0] == '/') {
                    if (_idx == 0) { _s = _s.substr(1); }
                }
                else if (_idx != 0) { _oss << "/"; }
                _oss << _s;
            }
        }
        else if (_uri("raw_path")->ok()) { _oss << _uri("raw_path")->string(); }
        if (_uri("params")->ok()) {
            bool _first{ true };
            _oss << "?";
            for (auto&& [_, _key, _value] : _uri("params")) {
                if (!_first) { _oss << "&"; }
                _first = false;
                _oss << _key << "="
                     << (_value->ok() ? zpt::url::r_encode(static_cast<std::string>(_value)) : "");
            }
        }
        if (_uri("anchor")->ok()) { _oss << "#" << _uri("anchor")->string(); }
    }
    _oss << std::flush;
    return _oss.str();
}

auto zpt::uri::to_regex(zpt::json const& _in) -> zpt::json {
    if (_in->type() == zpt::JSObject) { return zpt::uri::to_regex_object(_in); }
    if (_in->type() == zpt::JSArray) { return zpt::uri::to_regex_array(_in); }
    return _in;
}

auto zpt::uri::to_regex_object(zpt::json const& _in) -> zpt::json {
    zpt::json _to_return = zpt::json::object();
    for (auto&& [_, _key, _item] : _in) {
        if (_key == "path") {
            zpt::json _parts = zpt::json::array();
            for (auto&& [__, ___, _part] : _item) {
                auto _casted = static_cast<std::string>(_part);
                auto _length = _casted.length();
                if (_casted[0] == '{' && _casted[1] == ':' && _casted[_length - 2] == ':' &&
                    _casted[_length - 1] == '}') {
                    _casted = zpt::r_replace(zpt::r_replace(_casted, "{:", ""), ":}", "");
                    _parts << zpt::regex{ _casted };
                }
                else { _parts << _part; }
            }
            _to_return << "path" << _parts;
        }
        else {
            auto _casted = static_cast<std::string>(_item);
            auto _length = _casted.length();
            if (_casted[0] == '{' && _casted[1] == ':' && _casted[_length - 2] == ':' &&
                _casted[_length - 1] == '}') {
                _casted = zpt::r_replace(zpt::r_replace(_casted, "{:", ""), ":}", "");
                _to_return << _key << zpt::regex{ _casted };
            }
            else { _to_return << _key << _item; }
        }
    }
    return _to_return;
}

auto zpt::uri::to_regex_array(zpt::json const& _in) -> zpt::json {
    zpt::json _to_return = zpt::json::array();
    for (auto&& [_, __, _item] : _in) {
        auto _casted = static_cast<std::string>(_item);
        auto _length = _casted.length();
        if (_casted[0] == '{' && _casted[1] == ':' && _casted[_length - 2] == ':' &&
            _casted[_length - 1] == '}') {
            _casted = zpt::r_replace(zpt::r_replace(_casted, "{:", ""), ":}", "");
            _to_return << zpt::regex{ _casted };
        }
        else { _to_return << _item; }
    }
    return _to_return;
}

auto zpt::uri::compose(zpt::json const& _uri,
                       zpt::json const& _received_params,
                       zpt::json const& _allowed_param_names) -> zpt::json {
    expect(_uri->is_object(), "Expected an object as the first parameter");
    expect(!_allowed_param_names->ok() || _allowed_param_names->is_array(),
           "Expect an array as a second parameter");
    static std::vector<std::string> const _fixed{
        "page_size", "page_start_index", "fields", "order_by"
    };

    auto _new_uri = _uri->clone();
    auto _new_params = zpt::json::object();
    for (auto&& [_, __, _allowed] : _allowed_param_names) {
        auto _name = _allowed->string();
        if (_received_params(_name)->ok()) { _new_params << _name << _received_params(_name); }
    }
    for (auto _name : _fixed) {
        if (_received_params(_name)->ok()) { _new_params << _name << _received_params(_name); }
    }
    if (_new_params->size() != 0) { _new_uri["params"] |= _new_params; }

    return _new_uri;
}

auto zpt::uri::scheme::is_encrypted(zpt::json const& _uri) -> bool {
    return zpt::uri::scheme::has_option(_uri, "ssl");
}

auto zpt::uri::scheme::has_option(zpt::json const& _uri, std::string const& _search) -> bool {
    for (auto&& [_, __, _option] : _uri("options")) {
        if (_option == _search) { return true; }
    }
    return false;
}

auto zpt::uri::scheme::to_string(zpt::json const& _uri) -> std::string {
    std::ostringstream _oss;
    if (_uri("scheme")->ok()) {
        _oss << _uri("scheme")->string();
        if (_uri("options")->ok()) { _oss << "+" << zpt::join(_uri("options"), "+"); }
    }
    return _oss.str();
}

auto zpt::uri::path::to_string(zpt::json const& _uri) -> std::string {
    std::ostringstream _oss;
    if (_uri->type() == zpt::JSObject) {
        if (!static_cast<bool>(_uri("is_relative"))) { _oss << "/"; }
        auto const& _parts = _uri("path");
        for (size_t _idx = 0; _idx != _parts->size(); ++_idx) {
            auto _s = _parts(_idx)->string();
            if (_s[0] == '/') {
                if (_idx == 0) { _s = _s.substr(1); }
            }
            else if (_idx != 0) { _oss << "/"; }
            _oss << _s;
        }
    }
    else {
        _oss << (_uri(0) == "." || _uri(0) == ".." ? "" : "/") << zpt::join(_uri, "/")
             << std::flush;
    }
    return _oss.str();
}

auto zpt::uri::address::to_string(zpt::json const& _uri) -> std::string {
    std::ostringstream _oss;
    if (_uri->type() == zpt::JSObject) {
        if (_uri("domain")->ok()) {
            _oss << _uri("domain")->string();
            if (_uri("port")->ok()) { _oss << ":" << _uri("port"); }
        }
    }
    else { _oss << zpt::join(_uri, ":") << std::flush; }
    return _oss.str();
}

auto zpt::uri::address::resolve(std::string const& _address) -> zpt::json {
    auto _resolved = zpt::net::resolve_address(_address);
    zpt::json _result{ "ipv4", zpt::json::array(), "ipv6", zpt::json::array() };
    for (auto&& [_type, _ips] : _resolved) {
        for (auto& _ip : _ips) { _result[_type] << _ip; }
    }
    return _result;
}

auto zpt::uri::params::to_string(zpt::json const& _uri, bool _not_first) -> std::string {
    std::ostringstream _oss;
    if (_uri->type() == zpt::JSObject) {
        if (_uri("params")->ok()) {
            bool _first{ !_not_first };
            if (_first) { _oss << "?"; }
            for (auto&& [_, _key, _value] : _uri("params")) {
                if (!_first) { _oss << "&"; }
                _first = false;
                _oss << _key << "=" << (_value->ok() ? static_cast<std::string>(_value) : "");
            }
        }
        if (_uri("anchor")->ok()) { _oss << "#" << _uri("anchor")->string(); }
    }
    return _oss.str();
}
