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

#include <iostream>
#include <zapata/exceptions/CastException.h>
#include <zapata/exceptions/NoHeaderNameException.h>
#include <zapata/http/HTTPObj.h>
#include <zapata/http/HTTPParser.h>
#include <zapata/json/json.h>
#include <zapata/log/log.h>
#include <zapata/uri.h>
#include <zapata/uuid.h>

zpt::http::basic_request::basic_request() {
    this->__underlying["performative"] = zpt::ontology::to_str(zpt::Get);
    zpt::init(*this);
}

zpt::http::basic_request::basic_request(zpt::message _request, bool)
  : basic_request{} {
    auto _req_headers = _request->headers();

    this->__underlying["headers"]["Content-Type"] = zpt::network::resolve_content_type(_request);
    if (_req_headers("Cache-Control")->ok()) {
        this->__underlying["headers"]["Cache-Control"] = _req_headers("Cache-Control");
    }
    if (_req_headers("X-Conversation-ID")->ok()) {
        this->__underlying["headers"]["X-Conversation-ID"] = _req_headers("X-Conversation-ID");
    }
    if (_req_headers("X-Version")->ok()) {
        this->__underlying["headers"]["X-Version"] = _req_headers("X-Version");
    }

    this->__underlying //
      << "uri" << _request->uri();
}

zpt::http::basic_request::~basic_request() {}

auto zpt::http::basic_request::clone() const -> zpt::message {
    auto _other = std::make_shared<zpt::http::basic_request>();
    _other->__underlying = this->__underlying->clone();
    return _other;
}

auto zpt::http::basic_request::to_stream(std::ostream& _out) const -> zpt::basic_message const& {
    auto _headers = this->__underlying("headers");
    auto const& _uri = this->__underlying("uri");
    auto const& _type = _headers("Content-Type");

    std::string _body;
    std::filesystem::path _filepath;
    bool _is_attached{ false };

    if (_type->stringify().find("application/octet-stream") != std::string::npos) {
        static const std::string _att_name{ "filepath=" };
        auto _disposition = static_cast<std::string>(_headers("Content-Disposition"));
        auto _filepath_idx = _disposition.find(_att_name);
        expect(_filepath_idx != std::string::npos,
               "Binary data only allowed through file upload, please, set 'Content-Disposition: "
               "attachment; filepath=<path_to_file>");

        _filepath = std::filesystem::path{ zpt::r_trim(
          _disposition.substr(_filepath_idx + _att_name.length())) };
        _headers["Content-Length"] = std::filesystem::file_size(_filepath);
        _headers["Content-Disposition"] =
          std::format("attachment; filename={}", _filepath.filename().string());
        _is_attached = true;
    }
    else {
        auto const& _content = this->__underlying("body");
        if (_content->ok()) {
            if (_type->stringify().find("application/json") != std::string::npos) {
                _body.assign(_content->stringify());
            }
            else { _body.assign(static_cast<std::string>(_content)); }
            _headers["Content-Length"] = _body.length();
        }
    }

    _out << this->__underlying("performative")->string() << " " << _uri("raw_path")->string()
         << zpt::uri::params::to_string(_uri);

    _out << " HTTP/" << (_headers("X-Version")->ok() ? _headers("X-Version")->string() : "1.1")
         << CRLF;

    for (auto&& [_, _name, _value] : _headers) {
        _out << _name << ": " << static_cast<std::string>(_value) << CRLF;
    }
    if (!_headers("Host")->ok()) { _out << "Host: " << zpt::uri::address::to_string(_uri) << CRLF; }
    _out << CRLF;

    if (_is_attached) {
        std::ifstream _ifs;
        _ifs.open(_filepath);
        expect(_ifs.is_open(), "Couldn't open '" << _filepath << "'");
        _out << _ifs.rdbuf();
    }
    else { _out << _body; }

    return (*this);
}

auto zpt::http::basic_request::from_stream(std::istream& _in) -> zpt::basic_message& {
    static thread_local zpt::HTTPParser _p;
    _p.switchRoots(*this);
    _p.switchStreams(_in);
    try {
        _p.parse();
    }
    catch (std::exception const& _e) {
        throw;
    }
    catch (...) {
    }

    return (*this);
}

auto operator"" _HTTP_REQUEST(const char* _string, size_t _length) -> zpt::message {
    std::istringstream _oss;
    auto _to_return = zpt::make_message<zpt::http::basic_request>();
    _oss.str(std::string{ _string, _length });
    _oss >> _to_return;
    return _to_return;
}
