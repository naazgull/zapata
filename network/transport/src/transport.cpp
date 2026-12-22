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

#include <fcntl.h>
#include <zapata/config.h>
#include <zapata/exceptions/ClosedException.h>
#include <zapata/exceptions/NoMoreElementsException.h>
#include <zapata/transport/transport.h>
#include <zapata/uri/uri.h>

auto zpt::basic_transport::upgraded_from() const -> std::string const& {
    static std::string _default;
    return _default;
}

auto zpt::basic_transport::receive(zpt::stream _stream) const -> zpt::message {
    zpt::message _to_return;
    try {
        if (this->has_capability(zpt::transport_capability::SYNCHRONOUS)) {
            expect(_stream->state() == zpt::stream_state::IDLE ||
                     _stream->state() == zpt::stream_state::WAITING,
                   "Stream '" << _stream->uri() << "' not in a valid state for receiving `"
                              << zpt::stream_state_names[_stream->state()] << "`");

            if (_stream->state() == zpt::stream_state::IDLE) {
                _stream->state(zpt::stream_state::PROCESSING);
                _to_return = this->process_incoming_request(_stream);
            }
            else if (_stream->state() == zpt::stream_state::WAITING) {
                _stream->state(zpt::stream_state::IDLE);
                _to_return = this->process_incoming_reply(_stream);
            }
        }
        else { _to_return = this->process_incoming_request(_stream); }

        _to_return->uri() |= zpt::uri::parse(_stream->uri());

        if (_to_return->performative() == zpt::Reply) {
            zpt::color::manipulator _color;
            if (_to_return->status() < 300) { _color = zpt::color::green; }
            else if (_to_return->status() < 500) { _color = zpt::color::magenta; }
            else { _color = zpt::color::brred; }

            zlog("Received message via '" << _stream->uri() << "': " << zpt::color::white
                                          << zpt::ontology::to_str(_to_return->performative())
                                          << " " << zpt::uri::to_string(_to_return->uri())
                                          << zpt::color::reset << " -> " << _color
                                          << _to_return->status() << " " << _to_return->body()
                                          << zpt::color::reset,
                 zpt::trace);
        }
        else {
            zlog("Received message via '" << _stream->uri() << "': " << zpt::color::white
                                          << zpt::ontology::to_str(_to_return->performative())
                                          << " " << zpt::uri::to_string(_to_return->uri())
                                          << zpt::color::reset << " -> " << zpt::color::cyan
                                          << _to_return->body() << zpt::color::reset,
                 zpt::trace);
        }
    }
    catch (zpt::ClosedException const& _e) {
        _stream->state(zpt::stream_state::ERRORING_OUT);
        throw_with_line_nr(std::ios_base::failure, _e.what());
    }
    catch (std::ios_base::failure const& _e) {
        _stream->state(zpt::stream_state::ERRORING_OUT);
        throw;
    }
    return _to_return;
}

auto zpt::basic_transport::send(zpt::stream _stream, zpt::message _to_send) const -> void {
    if (this->has_capability(zpt::transport_capability::SYNCHRONOUS)) {
        expect(_stream->state() == zpt::stream_state::IDLE ||
                 _stream->state() == zpt::stream_state::PROCESSING ||
                 _stream->state() == zpt::stream_state::ERRORING_OUT,
               "Stream '" << _stream->uri() << "' not in a valid state for sending `"
                          << zpt::stream_state_names[_stream->state()] << "`");
    }

    try {
        _stream->write<zpt::message>(_to_send);
        if (_to_send->performative() == zpt::Reply) {
            zpt::color::manipulator _color;
            if (_to_send->status() < 300) { _color = zpt::color::green; }
            else if (_to_send->status() < 500) { _color = zpt::color::magenta; }
            else { _color = zpt::color::brred; }

            zlog("Sent message via '" << _stream->uri() << "': " << zpt::color::white
                                      << zpt::ontology::to_str(_to_send->performative()) << " "
                                      << zpt::uri::to_string(_to_send->uri()) << zpt::color::reset
                                      << " -> " << _color << _to_send->status() << " "
                                      << _to_send->body() << zpt::color::reset,
                 zpt::trace);
        }
        else {
            zlog("Sent message via '" << _stream->uri() << "': " << zpt::color::white
                                      << zpt::ontology::to_str(_to_send->performative()) << " "
                                      << zpt::uri::to_string(_to_send->uri()) << zpt::color::reset
                                      << " -> " << zpt::color::cyan << _to_send->body()
                                      << zpt::color::reset,
                 zpt::trace);
        }
    }
    catch (zpt::ClosedException const& _e) {
        _stream->state(zpt::stream_state::ERRORING_OUT);
        throw_with_line_nr(std::ios_base::failure, _e.what());
    }
    catch (std::ios_base::failure const& _e) {
        _stream->state(zpt::stream_state::ERRORING_OUT);
        return;
    }

    if (this->has_capability(zpt::transport_capability::SYNCHRONOUS)) {
        if (_stream->state() == zpt::stream_state::IDLE) {
            _stream->state(zpt::stream_state::WAITING);
        }
        else if (_stream->state() == zpt::stream_state::PROCESSING ||
                 _stream->state() == zpt::stream_state::ERRORING_OUT) {
            _stream->state(zpt::stream_state::IDLE);
        }
    }
}

auto zpt::basic_transport::publish(zpt::message) const -> void {
    expect(this->has_capability(zpt::transport_capability::PUB_SUB),
           "Transport isn't capable of PUB-SUB");
}

zpt::network::layer::layer(zpt::json _global_config)
  : __configuration{ _global_config } {
    this->add_content_provider("*/*",
                               zpt::network::layer::translate_from_default,
                               zpt::network::layer::translate_to_default);
    this->add_content_provider(
      "text", zpt::network::layer::translate_from_raw, zpt::network::layer::translate_to_raw);
    this->add_content_provider(
      "text/plain", zpt::network::layer::translate_from_raw, zpt::network::layer::translate_to_raw);
    this->add_content_provider(
      "json", zpt::network::layer::translate_from_json, zpt::network::layer::translate_to_json);
    this->add_content_provider("application/json",
                               zpt::network::layer::translate_from_json,
                               zpt::network::layer::translate_to_json);
    this->add_content_provider("text/x-json",
                               zpt::network::layer::translate_from_json,
                               zpt::network::layer::translate_to_json);
    this->add_content_provider(
      "text/xml", zpt::network::layer::translate_from_xml, zpt::network::layer::translate_to_xml);
}

auto zpt::network::layer::add(std::string const& _scheme,
                              zpt::transport _transport,
                              zpt::json _aliases) -> zpt::network::layer& {
    if (!this->__configuration("transport")("addresses")->ok()) {
        this->__configuration["transport"]["addresses"] = zpt::json::array();
    }
    if (_scheme != "self") {
        std::string _host;
        std::string _port;
        std::uint32_t _port_i = this->__configuration(_scheme)("port")->ok()
                                  ? this->__configuration(_scheme)("port")->integer()
                                  : 0;

        if (this->__configuration(_scheme)->ok() &&
            (this->__configuration(_scheme)("bind")->ok() ||
             this->__configuration(_scheme)("port")->ok() ||
             this->__configuration(_scheme)("path")->ok())) {
            if (!this->__configuration(_scheme)("bind")->ok() &&
                !this->__configuration(_scheme)("path")->ok()) {
                this->__configuration[_scheme]["bind"] = "0.0.0.0";
            }

            if (this->__configuration(_scheme)("address")->ok()) {
                _host.assign(this->__configuration(_scheme)("address")->string());
            }
            else if (!this->__configuration(_scheme)("path")->ok()) {
                auto _bind = this->__configuration(_scheme)("bind");
                if (_bind->ok() && _bind != "0.0.0.0") { _host.assign(_bind->string()); }
                else { _host.assign(zpt::net::getip()); }
            }

            if (this->__configuration(_scheme)("port")->ok()) {
                _port.assign(std::format(":{}", this->__configuration(_scheme)("port")->integer()));
            }
            else if (this->__configuration(_scheme)("path")->ok()) {
                _port.assign(this->__configuration(_scheme)("path")->string());
            }
            else {
                auto _protocol = _scheme == "upnp" ? "udp" : "tcp";
                _port_i = zpt::net::get_available_port(_protocol, 9999);
                _port.assign(std::format(":{}", _port_i));
                this->__configuration[_scheme]["port"] = _port_i;
            }

            this->__configuration[_scheme]["address"] = _host;
        }
        else if (this->__configuration("transport")("default")->ok() &&
                 this->__configuration("transport")("default")->string() == _scheme) {
            auto _protocol = _scheme == "upnp" ? "udp" : "tcp";
            _port_i = zpt::net::get_available_port(_protocol, 9999);
            _host.assign(zpt::net::getip());
            _port.assign(std::format(":{}", _port_i));

            this->__configuration[_scheme] +=
              { "address", _host, "bind", "0.0.0.0", "port", _port_i };
        }

        if (!this->__configuration(_scheme)("public")->ok() &&
            !this->__configuration(_scheme)("path")->ok() && !_host.empty() && _port_i != 0) {
            this->__configuration[_scheme]["public"] = {
                "address", _host,     "port",
                _port_i,   "options", this->__configuration(_scheme)("options")
            };
        }
        else if (this->__configuration(_scheme)("public")->ok()) {
            _transport->normalise_uri(this->__configuration[_scheme]["public"]);
        }

        this->__configuration["transport"]["addresses"]
          << std::format("{}://{}{}", _scheme, _host, _port);
    }

    this->__underlying.insert(std::make_pair(_scheme, _transport));
    if (_aliases->ok() && _aliases->is_array()) {
        this->__configuration[_scheme] << "aliases" << _aliases;
        for (auto&& [_, __, _alias] : _aliases) {
            this->__underlying.insert(std::make_pair(static_cast<std::string>(_alias), _transport));
        }
    }
    return (*this);
}

auto zpt::network::layer::get(std::string const& _scheme) const -> const zpt::transport {
    auto _found = this->__underlying.find(_scheme);
    if (_found == this->__underlying.end()) {
        throw_with_line_nr(zpt::NoMoreElementsException,
                           "there is no such transport '" << _scheme << "'");
    }
    return _found->second;
}

auto zpt::network::layer::remove(std::string const& _scheme) -> zpt::network::layer& {
    for (auto&& [_, __, _alias] : this->__configuration(_scheme)("aliases")) {
        this->__underlying.erase(_alias);
    }
    this->__underlying.erase(_scheme);
    return (*this);
}

auto zpt::network::layer::clear() -> zpt::network::layer& {
    this->__underlying.clear();
    return (*this);
}

auto zpt::network::layer::translate(std::istream& _io, std::string _mime) const -> zpt::json {
    auto _found = this->__content_providers.find(_mime);
    if (_found != this->__content_providers.end()) { return std::get<0>(_found->second)(_io); }
    else { return zpt::network::layer::translate_from_default(_io); }
    return json_null;
}

auto zpt::network::layer::translate(std::ostream& _io, std::string _mime, zpt::json _content) const
  -> std::string {
    auto _found = this->__content_providers.find(_mime);
    if (_found != this->__content_providers.end()) {
        return std::get<1>(_found->second)(_io, _content);
    }
    else { return zpt::network::layer::translate_to_json(_io, _content); }
}

auto zpt::network::layer::begin() const -> std::map<std::string, zpt::transport>::const_iterator {
    return this->__underlying.begin();
}

auto zpt::network::layer::end() const -> std::map<std::string, zpt::transport>::const_iterator {
    return this->__underlying.end();
}

auto zpt::network::layer::resolve(std::string _uri) const -> zpt::transport {
    auto _parsed = zpt::uri::parse(_uri);
    return this->get(_parsed("scheme"));
}

auto zpt::network::layer::add_content_provider(std::string const& _mime,
                                               translate_from_func _callback_from,
                                               translate_to_func _callback_to)
  -> zpt::network::layer& {
    this->__content_providers.insert(std::pair(_mime, std::tuple(_callback_from, _callback_to)));
    return (*this);
}

auto zpt::network::layer::translate_from_default(std::istream& _io) -> zpt::json {
    try {
        return zpt::network::layer::translate_from_json(_io);
    }
    catch (...) {
    }
    return zpt::network::layer::translate_from_raw(_io);
}

auto zpt::network::layer::translate_to_default(std::ostream& _io, zpt::json _content)
  -> std::string {
    try {
        return zpt::network::layer::translate_to_json(_io, _content);
    }
    catch (...) {
    }
    return zpt::network::layer::translate_to_raw(_io, _content);
}

auto zpt::network::layer::translate_from_json(std::istream& _io) -> zpt::json {
    zpt::json _to_return;
    _io >> _to_return;
    return _to_return;
}

auto zpt::network::layer::translate_to_json(std::ostream& _io, zpt::json _content) -> std::string {
    _io << _content << std::flush;
    return "application/json";
}

auto zpt::network::layer::translate_from_raw(std::istream& _io) -> zpt::json {
    std::string _content;
    _io.seekg(0, std::ios::end);
    _content.reserve(_io.tellg());
    _io.seekg(0, std::ios::beg);
    _content.assign((std::istreambuf_iterator<char>(_io)), std::istreambuf_iterator<char>());
    return { _content };
}

auto zpt::network::layer::translate_to_raw(std::ostream& _io, zpt::json _content) -> std::string {
    _io << _content << std::flush;
    return "text/plain";
}

auto zpt::network::layer::translate_from_xml(std::istream& _io) -> zpt::json {
    std::string _content;
    _io.seekg(0, std::ios::end);
    _content.reserve(_io.tellg());
    _io.seekg(0, std::ios::beg);
    _content.assign((std::istreambuf_iterator<char>(_io)), std::istreambuf_iterator<char>());
    return { _content };
}

auto zpt::network::layer::translate_to_xml(std::ostream& _io, zpt::json) -> std::string {
    _io << "" << std::flush;
    return "text/xml";
}

auto zpt::network::resolve_content_type(zpt::message _message) -> std::string {
    if (_message->headers()("Content-Type")->ok()) {
        return _message->headers()("Content-Type")->string();
    }
    if (_message->headers()("Accept")->ok()) {
        auto _accept = _message->headers()("Accept")->string();
        auto _mime_types = zpt::split(_accept, ",");
        double _weight{ 0 };
        std::string _highest{ "*/*" };
        for (auto&& [_, __, _mime] : _mime_types) {
            auto _semicolon = _mime->string().find(";");
            auto _mime_name = _mime->string().substr(0, _semicolon);
            if (_semicolon != std::string::npos) {
                auto _mime_weight = _mime->string().substr(_semicolon);
                double _w{ 0 };
                std::istringstream _iss;
                _iss.str(_mime_weight);
                _iss >> _w;
                if (_w > _weight) {
                    _highest.assign(_mime_name);
                    _weight = _w;
                }
            }
            else { return _mime_name; }
        }
        return _highest;
    }
    return "*/*";
}

auto zpt::network::default_transport() -> std::string const& {
    static std::string _transport = zpt::GLOBAL_CONFIG()("transport")("default")->ok()
                                      ? zpt::GLOBAL_CONFIG()("transport")("default")->string()
                                      : "tcp";
    return _transport;
}

auto zpt::network::is_encrypted(zpt::json const& _config) -> bool {
    return zpt::network::has_option(_config, "ssl");
}

auto zpt::network::has_option(zpt::json const& _config, std::string const& _search) -> bool {
    for (auto&& [_, __, _option] : _config("options")) {
        if (_option == _search) { return true; }
    }
    return false;
}

auto zpt::network::default_certificates() -> std::tuple<std::string, std::string> const& {
    static std::tuple<std::string, std::string> _cert_files{
        static_cast<std::string>(zpt::GLOBAL_CONFIG()("transport")("ssl")("cert_file")),
        static_cast<std::string>(zpt::GLOBAL_CONFIG()("transport")("ssl")("key_file"))
    };
    return _cert_files;
}

auto zpt::TRANSPORT_LAYER(zpt::json _config) -> zpt::network::layer& {
    static zpt::network::layer _global{ _config };
    return _global;
}

auto zpt::make_request(std::string const& _transport) -> zpt::message {
    return zpt::TRANSPORT_LAYER().get(_transport)->make_request();
}

auto zpt::make_reply(std::string const& _transport, zpt::message _request) -> zpt::message {
    if (_request == nullptr) { return zpt::TRANSPORT_LAYER().get(_transport)->make_reply(); }
    return zpt::TRANSPORT_LAYER().get(_transport)->make_reply(_request);
}

auto zpt::normalise_uri(zpt::json& _uri) -> void {
    if (!_uri("scheme")->ok()) { return; };
    zpt::TRANSPORT_LAYER().get(_uri("scheme")->string())->normalise_uri(_uri);
}
