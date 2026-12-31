/**
 * @file engine.cpp
 * @brief Transport engine implementation for network I/O and event dispatch.
 *
 * Implements the zpt::transports::engine class and the receive, send, process,
 * and call event operations defined in the engine header.
 */

#include <zapata/globals.h>
#include <zapata/transport.h>
#include <zapata/transport/engine.h>

namespace {
/** @brief Builds an error JSON body from an exception.
 *
 * Extracts the error code, exception type name, and diagnostic message
 * from the caught exception to build a structured error response.
 *
 * @tparam T Exception type (std::exception, std::bad_alloc, or zpt::failed_expectation).
 * @param _e Exception to extract error information from.
 * @return JSON object with "error", "exception", and "what" fields. */
template<typename T>
auto get_error_body(T const& _e) -> zpt::json {
    int _error{ 500 };
    if constexpr (std::is_same_v<T, zpt::failed_expectation>) { _error = _e.code(); }

    zpt::json _to_return{ "error", _error, "exception", zpt::demangle(typeid(T).name()) };
    if constexpr (std::is_same_v<T, std::bad_alloc>) {
        _to_return["what"] = "Unable to allocate memory outside configure maximum value.";
    }
    else { _to_return["what"] = _e.what(); }
    return _to_return;
}

/** @brief Reports an error by building and returning an error response message.
 *
 * For synchronous transports, constructs an error reply with status code and
 * exception details. For asynchronous transports, logs the error and unmutes
 * the stream without sending a reply. Respects the PROPAGATE_EXCEPTION flag.
 *
 * @tparam T Exception type.
 * @param _e Exception to report.
 * @param _stream Source stream for the error.
 * @param _polling Polling instance for stream management.
 * @return Error reply message for synchronous transports, nullptr otherwise. */
template<typename T>
auto report_error(T const& _e, zpt::stream _stream, zpt::polling::ptr _polling) -> zpt::message {
#ifdef PROPAGATE_EXCEPTION
    throw _e;
#endif
    auto _transport = zpt::TRANSPORT_LAYER() //
                        .get(_stream->transport());

    if (_polling->is_in_shutdown()) { return nullptr; }
    if (!_transport->has_capability(zpt::transport_capability::SYNCHRONOUS) &&
        !_transport->has_capability(zpt::transport_capability::MULTIPLEXED)) {
        zlog(_e.what(), zpt::error);
        return nullptr;
    }

    auto _reply = _transport->make_reply();
    auto _body = ::get_error_body(_e);
    _reply //
      ->status(_body("error")->integer())
      .header("Content-type", "application/json")
      .body() = _body;

    return _reply;
}
} // namespace

zpt::events::receive::receive(zpt::transports::engine::ptr _engine,
                              zpt::polling::ptr _polling,
                              zpt::stream _stream)
  : __engine{ _engine }
  , __polling{ _polling }
  , __stream{ _stream } {}

zpt::events::receive::~receive() {
    this->__polling->unmute(this->__stream);
    for (auto& _event : this->__events) {
        this->__engine->dispatcher()->trigger(std::move(_event));
    }
}

auto zpt::events::receive::initialize(zpt::event_initialization&) -> void {}

auto zpt::events::receive::blocked() const -> bool { return false; }

auto zpt::events::receive::authorized() const -> bool { return true; }

auto zpt::events::receive::catch_error(std::exception const& _e,
                                       zpt::events::dispatcher::ptr _dispatcher) -> bool {
    auto _reply = ::report_error(_e, this->__stream, this->__polling);
    if (_reply != nullptr) {
        this->__events.push_back(
          std::move(_dispatcher->make<zpt::events::send>(this->__polling, this->__stream, _reply)));
        return true;
    }
    return false;
}

auto zpt::events::receive::catch_error(std::bad_alloc const& _e,
                                       zpt::events::dispatcher::ptr _dispatcher) -> bool {
    auto _reply = ::report_error(_e, this->__stream, this->__polling);
    if (_reply != nullptr) {
        this->__events.push_back(
          std::move(_dispatcher->make<zpt::events::send>(this->__polling, this->__stream, _reply)));
        return true;
    }
    return false;
}

auto zpt::events::receive::catch_error(zpt::failed_expectation const& _e,
                                       zpt::events::dispatcher::ptr _dispatcher) -> bool {
    auto _reply = ::report_error(_e, this->__stream, this->__polling);
    if (_reply != nullptr) {
        this->__events.push_back(
          std::move(_dispatcher->make<zpt::events::send>(this->__polling, this->__stream, _reply)));
        return true;
    }
    return false;
}

auto zpt::events::receive::check_upgrade(zpt::message _received,
                                         zpt::events::dispatcher::ptr _dispatcher) -> bool {
    auto _upgrade = _received->headers()("Upgrade");
    if (_upgrade->ok()) {
        auto _value = _upgrade->string();

        if (_received->performative() == zpt::Reply) {
            expect(_received->status() == 101, "Server didn't comply with the upgrade request");
            _received //
              ->header("Content-Type", "application/json")
              .body() = { "stream",
                          { "local_id",
                            this->__stream->uuid().to_string(),
                            "remote_id",
                            _received->headers()("X-Stream-Remote-ID") } };

            if (_value == "websocket") { _value = "ws"; }
            this->__polling->upgrade(this->__stream, _value);
            return false;
        }
        else {
            auto _transport = zpt::TRANSPORT_LAYER() //
                                .get(this->__stream->transport());
            auto _reply = _transport->make_reply(_received);
            _reply //
              ->status(101)
              .header("Upgrade", _value)
              .header("Connection", "upgrade")
              .header("X-Stream-Remote-ID", this->__stream->uuid().to_string());

            if (_value == "websocket") {
                _value = "ws";

                std::string _key;
                if (_received->headers()("Sec-WebSocket-Key")->ok()) {
                    _key.assign(_received->headers()("Sec-WebSocket-Key")->string());
                }
                _key.insert(_key.length(), "258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
                _reply->header("Sec-WebSocket-Accept",
                               zpt::base64::r_encode(zpt::crypto::sha1_bytes(_key)));
            }

            auto _metadata = _received->clone();
            _metadata //
              ->header("Connection", "")
              .header("Upgrade", "");
            this->__stream->metadata(std::make_any<zpt::message>(_metadata));
            this->__polling->upgrade(this->__stream, _value);

            this->__events.push_back(std::move(
              _dispatcher->make<zpt::events::send>(this->__polling, this->__stream, _reply)));
            return true;
        }
    }
    return false;
}

auto zpt::events::receive::operator()(zpt::events::dispatcher::ptr _dispatcher)
  -> zpt::events::state {
    auto _transport = zpt::TRANSPORT_LAYER() //
                        .get(this->__stream->transport());
    try {
        auto _received = _transport->receive(this->__stream);
        if (_received != nullptr && !_received->empty() && !this->__polling->is_in_shutdown() &&
            !_dispatcher->is_in_shutdown()) {

            if (this->check_upgrade(_received, _dispatcher)) { return zpt::events::finish; }

            this->__events =
              this->__engine->resolve(_received, [this, _dispatcher](zpt::event& _event) {
                  zpt::events::transport_event_init _init;
                  _init.__dispatcher = _dispatcher;
                  _init.__polling = this->__polling;
                  _init.__stream = this->__stream;
                  _event->initialize(_init);
              });

            if (this->__events.size() == 0) {
                if ((_transport->has_capability(zpt::transport_capability::SYNCHRONOUS) ||
                     _transport->has_capability(zpt::transport_capability::MULTIPLEXED)) &&
                    !_transport->has_capability(zpt::transport_capability::PUB_SUB) &&
                    _received->performative() != zpt::Reply &&
                    _received->headers()("X-Reply") != "discard") {
                    auto _to_send = _transport->make_reply(_received);
                    _to_send->status(404);
                    this->__events.push_back(std::move(_dispatcher->make<zpt::events::send>(
                      this->__polling, this->__stream, _to_send)));
                }
                else {
                    zlog("Couldn't find a callback for '" << _received->resource() << "'",
                         zpt::alert);
                }
            }
            return zpt::events::finish;
        }
    }
    catch (zpt::InterruptedException const& _e) {
    }
    catch (zpt::SyntaxErrorException const& _e) {
        zlog("Unparsable content received on '" << this->__stream->uri() << "': " << _e.what(),
             zpt::warning);
    }
    catch (std::ios_base::failure const& _e) {
        zlog("Stream failure on '" << this->__stream->uri() << "': " << _e.what(), zpt::error);
    }
#ifndef PROPAGATE_EXCEPTION
    catch (std::bad_alloc const& _e) {
        this->catch_error(_e, _dispatcher);
    }
    catch (std::exception const& _e) {
        this->catch_error(_e, _dispatcher);
    }
#endif
    return zpt::events::abort;
}

zpt::events::send::send(zpt::polling::ptr _polling, zpt::stream _stream, zpt::message _to_send)
  : __polling{ _polling }
  , __stream{ _stream }
  , __to_send{ _to_send } {}

zpt::events::send::~send() {}

auto zpt::events::send::initialize(zpt::event_initialization&) -> void {}

auto zpt::events::send::blocked() const -> bool { return false; }

auto zpt::events::send::authorized() const -> bool { return true; }

auto zpt::events::send::catch_error(std::exception const&, zpt::events::dispatcher::ptr) -> bool {
    return false;
}

auto zpt::events::send::catch_error(std::bad_alloc const&, zpt::events::dispatcher::ptr) -> bool {
    return false;
}

auto zpt::events::send::catch_error(zpt::failed_expectation const&, zpt::events::dispatcher::ptr)
  -> bool {
    return false;
}

auto zpt::events::send::operator()(zpt::events::dispatcher::ptr) -> zpt::events::state {
    if (!this->__polling->mute(this->__stream)) {
        if (this->__polling->is_alive(this->__stream->uuid())) { return zpt::events::retrigger; }
        else {
            zlog("Cancelling message to '" << this->__stream->uri()
                                           << "', stream is no longer alive",
                 zpt::warning);
            return zpt::events::abort;
        }
    }

    auto _transport = zpt::TRANSPORT_LAYER() //
                        .get(this->__stream->transport());
    try {
        _transport->send(this->__stream, this->__to_send);
    }
    catch (std::ios_base::failure const& _e) {
        zlog("Stream failure on '" << this->__stream->uri() << "': " << _e.what(), zpt::error);
    }

    if (!this->__polling->unmute(this->__stream)) { return zpt::events::abort; }

    return zpt::events::finish;
}

zpt::events::process::process(zpt::message _received)
  : __received{ _received }
  , __context{ nullptr } {}

zpt::events::process::process(zpt::message _received, zpt::call_context::ptr _context)
  : __received{ _received }
  , __context{ _context } {}

zpt::events::process::~process() {
    if (this->__stream->state() == zpt::stream_state::DISCONNECTED) { return; }

#ifndef PROPAGATE_EXCEPTION
    try {
#endif
        auto _transport = zpt::TRANSPORT_LAYER() //
                            .get(this->__stream->transport());

        if (this->__received->performative() != zpt::Reply && this->__to_send->status() > 100 &&
            (_transport->has_capability(zpt::transport_capability::SYNCHRONOUS) ||
             _transport->has_capability(zpt::transport_capability::MULTIPLEXED)) &&
            !_transport->has_capability(zpt::transport_capability::PUB_SUB) &&
            this->__received->headers()("X-Reply") != "discard" &&
            this->__received->acquire_reply()) {

            this->__dispatcher->trigger<zpt::events::send>(
              this->__polling, this->__stream, this->__to_send);
        }
#ifndef PROPAGATE_EXCEPTION
    }
    catch (std::bad_alloc const& _e) {
        this->catch_error(_e, this->__dispatcher);
    }
    catch (std::exception const& _e) {
        this->catch_error(_e, this->__dispatcher);
    }
#endif
}

auto zpt::events::process::transport_type() const -> std::string const& {
    return this->__stream->transport();
}

auto zpt::events::process::stream() const -> zpt::stream { return this->__stream; }

auto zpt::events::process::received() const -> zpt::message const { return this->__received; }

auto zpt::events::process::to_send() -> zpt::message { return this->__to_send; }

auto zpt::events::process::context() const -> zpt::call_context::ptr { return this->__context; }

auto zpt::events::process::context(zpt::call_context::ptr _context) -> process& {
    this->__context = _context;
    return (*this);
}

auto zpt::events::process::initialize(zpt::event_initialization& _init) -> void {
    auto _transport_init = reinterpret_cast<zpt::events::transport_event_init&>(_init);
    this->__dispatcher = _transport_init.__dispatcher.lock();
    this->__polling = _transport_init.__polling;
    this->__stream = _transport_init.__stream;
    auto _transport = zpt::TRANSPORT_LAYER() //
                        .get(this->__stream->transport());
    this->__to_send = _transport->make_reply(this->__received);
    this
      ->__to_send //
      ->status(0)
      .header("Content-Type", "application/json");
}

auto zpt::events::process::blocked() const -> bool {
    return this->__context != nullptr && !this->__context->is_replied();
}

auto zpt::events::process::authorized() const -> bool { return true; }

auto zpt::events::process::catch_error(std::exception const& _e, zpt::events::dispatcher::ptr)
  -> bool {
    if (this->__received->headers()("X-Reply") == "discard") { return false; }
    auto _reply = ::report_error(_e, this->__stream, this->__polling);
    if (_reply != nullptr) {
        this
          ->__to_send //
          ->status(_reply->status())
          .body() = _reply->body();
        return true;
    }
    return false;
}

auto zpt::events::process::catch_error(std::bad_alloc const& _e, zpt::events::dispatcher::ptr)
  -> bool {
    if (this->__received->headers()("X-Reply") == "discard") { return false; }
    auto _reply = ::report_error(_e, this->__stream, this->__polling);
    if (_reply != nullptr) {
        this
          ->__to_send //
          ->status(_reply->status())
          .body() = _reply->body();
        return true;
    }
    return false;
}

auto zpt::events::process::catch_error(zpt::failed_expectation const& _e,
                                       zpt::events::dispatcher::ptr) -> bool {
    if (this->__received->headers()("X-Reply") == "discard") { return false; }
    auto _reply = ::report_error(_e, this->__stream, this->__polling);
    if (_reply != nullptr) {
        this
          ->__to_send //
          ->status(_reply->status())
          .body() = _reply->body();
        return true;
    }
    return false;
}

zpt::transports::engine::engine(zpt::json _config)
  : __configuration{ _config }
  , __dispatcher{ zpt::allocate_shared<zpt::events::dispatcher>(
      "transport",
      _config("limits")("max_workers")->ok() ? _config("limits")("max_workers")->integer() : 1) } {
    this->__delegate_callback = [this](zpt::polling::ptr _poll, zpt::stream _stream) -> bool {
#ifndef PROPAGATE_EXCEPTION
        try {
#endif
            this->__dispatcher->trigger<zpt::events::receive>(
              this->shared_from_this(), _poll, _stream);
            return true;
#ifndef PROPAGATE_EXCEPTION
        }
        catch (std::bad_alloc const& _e) {
            auto _reply = ::report_error(_e, _stream, _poll);
            if (_reply != nullptr) {
                this->__dispatcher->trigger<zpt::events::send>(_poll, _stream, _reply);
            }
        }
        catch (std::exception const& _e) {
            auto _reply = ::report_error(_e, _stream, _poll);
            if (_reply != nullptr) {
                this->__dispatcher->trigger<zpt::events::send>(_poll, _stream, _reply);
            }
        }
#endif
        return true;
    };
    zpt::STREAM_POLLING()->register_delegate(this->__delegate_callback);

    auto _event_init = zpt::allocate_shared<zpt::events::transport_event_init>();
    _event_init->__polling = zpt::STREAM_POLLING();
    _event_init->__dispatcher = this->__dispatcher;
    this
      ->__dispatcher //
      ->set_event_initialization(_event_init)
      .start_consumers();
}

zpt::transports::engine::~engine() {
    zpt::STREAM_POLLING()->unregister_delegate(this->__delegate_callback);
}

auto zpt::transports::engine::add_resolver(zpt::events::resolver _resolver)
  -> zpt::transports::engine& {
    this->__resolvers.push_back(_resolver);
    return (*this);
}

auto zpt::transports::engine::remove_resolver(zpt::events::resolver _resolver)
  -> zpt::transports::engine& {
    for (auto _it = this->__resolvers.begin(); _it != this->__resolvers.end();) {
        if (_it->get() == _resolver.get()) { _it = this->__resolvers.erase(_it); }
        else { ++_it; }
    }
    return (*this);
}

auto zpt::transports::engine::resolve(zpt::message _received,
                                      zpt::events::initializer_t _initializer) const
  -> std::list<zpt::event> {
    std::list<zpt::event> _return;
    for (auto& _resolver : this->__resolvers) {
#ifndef PROPAGATE_EXCEPTION
        try {
#endif
            auto _events = _resolver->resolve(_received, _initializer);
            _return.merge(_events);
#ifndef PROPAGATE_EXCEPTION
        }
        catch (...) {
        }
#endif
    }
    return _return;
}

auto zpt::transports::engine::dispatcher() -> zpt::events::dispatcher::ptr {
    return this->__dispatcher;
}

auto zpt::transports::engine::shutdown() -> zpt::transports::engine& {
    this->__dispatcher->stop_consumers();
    return (*this);
}

auto zpt::events::discard::blocked() const -> bool { return false; }

auto zpt::events::discard::operator()(zpt::events::dispatcher::ptr) -> zpt::events::state {
    return zpt::events::finish;
}

auto zpt::events::process_call_reply::blocked() const -> bool { return false; }

auto zpt::events::process_call_reply::operator()(zpt::events::dispatcher::ptr _dispatcher
                                                 [[maybe_unused]]) -> zpt::events::state {
    this->context()->reply(this->received());
    return zpt::events::finish;
}

auto zpt::TRANSPORT_ENGINE(zpt::json _config) -> zpt::transports::engine::ptr {
    static auto _global = std::make_shared<zpt::transports::engine>(_config);
    return _global;
}
