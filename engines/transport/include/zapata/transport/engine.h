/**
 * @file engine.h
 * @brief Transport engine for handling network I/O and event dispatch.
 *
 * Provides the main processing loop that integrates transports with
 * the event system. Handles receiving messages from streams, resolving
 * them to event handlers, and dispatching responses.
 *
 * Key types:
 * - `zpt::transports::engine` - Main engine class
 * - `zpt::events::receive` - Event for receiving messages
 * - `zpt::events::send` - Event for sending messages
 * - `zpt::events::process` - Base class for message handlers
 *
 * @see zpt::transports::engine
 * @see zpt::events::process
 */

#pragma once

#include <list>
#include <zapata/events.h>
#include <zapata/exceptions/NoSuchElementException.h>
#include <zapata/net/socket.h>
#include <zapata/startup.h>
#include <zapata/streams.h>
#include <zapata/transport.h>
#include <zapata/uri.h>
#include <zapata/uuid.h>

namespace {
constexpr unsigned int UNRESOLVED = 0;
constexpr unsigned int IS_SELF = 1;
constexpr unsigned int IS_EXTERNAL = 2;
constexpr unsigned int HAS_PUB_SUB = 3;
} // namespace

namespace zpt {
namespace transports {

/**
 * @brief Transport engine coordinating network I/O with event dispatch.
 *
 * The engine manages the lifecycle of network communication:
 * 1. Receives messages from streams via polling
 * 2. Resolves messages to registered event handlers
 * 3. Dispatches events to consumer threads
 * 4. Sends responses back through streams
 *
 * @par Example
 * @code
 * auto engine = zpt::TRANSPORT_ENGINE(config);
 * engine->add_resolver(my_resolver);
 *
 * // Engine runs in background, processing incoming connections
 * engine->dispatcher()->trap();  // Wait for shutdown
 * @endcode
 */
class engine : public std::enable_shared_from_this<engine> {
  public:
    using ptr = std::shared_ptr<engine>;

    /**
     * @brief Constructs an engine with the given configuration.
     * @param _config Configuration JSON object for the transport engine.
     * @return void (constructors implicitly initialize the object).
     */
    engine(zpt::json _config);
    /**
     * @brief Destructor.
     * @return void (destructors implicitly clean up the object).
     */
    virtual ~engine();

    /**
     * @brief Adds an event resolver for routing messages.
     * @param _resolver Resolver function for message routing.
     * @return Reference to this engine.
     */
    auto add_resolver(zpt::events::resolver _resolver) -> engine&;
    /**
     * @brief Removes the given event resolver from routing messages.
     * @param _resolver Resolver function to remove.
     * @return Reference to this engine.
     */
    auto remove_resolver(zpt::events::resolver _resolver) -> engine&;
    /**
     * @brief Resolves a message to matching event handlers.
     * @param _received Incoming message.
     * @param _initializer Event initializer function.
     * @return List of resolved events.
     */
    auto resolve(zpt::message _received, zpt::events::initializer_t _initializer) const
      -> std::list<zpt::event>;
    /**
     * @brief Returns the event dispatcher.
     * @return Shared pointer to event dispatcher.
     */
    auto dispatcher() -> zpt::events::dispatcher::ptr;
    /**
     * @brief Initiates engine shutdown.
     * @return Reference to this engine.
     */
    auto shutdown() -> engine&;

  private:
    /** @brief Configuration passed to the engine at construction. */
    zpt::json __configuration;
    /** @brief List of event resolvers for message routing. */
    std::vector<zpt::events::resolver> __resolvers;
    /** @brief Event dispatcher for triggering receive/send/process events. */
    zpt::events::dispatcher::ptr __dispatcher{ nullptr };
    /** @brief Delegate function registered with the polling instance. */
    zpt::polling::delegate_fn_type __delegate_callback{ nullptr };
};
} // namespace transports

namespace events {

/**
 * @brief Initialization data passed to transport events.
 *
 * Contains references to the dispatcher, polling instance, and
 * stream for use during event processing.
 */
class transport_event_init : public zpt::event_initialization {
  public:
    zpt::events::dispatcher::weak_ptr __dispatcher; ///< Event dispatcher
    zpt::polling::ptr __polling{ nullptr };         ///< I/O polling instance
    zpt::stream __stream{ nullptr };                ///< Source stream
};

/**
 * @brief Event operation for receiving messages from a stream.
 *
 * Reads a message from the stream using the appropriate transport,
 * resolves it to handlers, and triggers processing events.
 */
class receive {
  public:
    /**
     * @brief Constructs a receive event for the given engine, polling instance, and stream.
     * @param _engine Transport engine reference.
     * @param _polling I/O polling instance.
     * @param _stream Source stream to receive from.
     * @return void (constructors implicitly initialize the object).
     */
    receive(zpt::transports::engine::ptr _engine, zpt::polling::ptr _polling, zpt::stream _stream);
    receive(zpt::events::receive const& _rhs) = delete;
    receive(zpt::events::receive&& _rhs) = delete;
    /**
     * @brief Destructor.
     * @return void (destructors implicitly clean up the object).
     */
    virtual ~receive();

    auto operator=(zpt::events::receive const& _rhs) -> receive& = delete;
    auto operator=(zpt::events::receive&& _rhs) -> receive& = delete;

    /**
     * @brief Stores dispatcher and polling references from initialization data.
     * @param init Event initialization data.
     * @return void
     */
    auto initialize(zpt::event_initialization& init) -> void;
    /** @brief Returns false (receive events are never blocked).
     * @return False. */
    auto blocked() const -> bool;
    /** @brief Returns true (receive events are always authorized).
     * @return True. */
    auto authorized() const -> bool;
    /** @brief Handles generic exceptions during receive. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False. */
    auto catch_error(std::exception const& _e, zpt::events::dispatcher::ptr _dispatcher) -> bool;
    /** @brief Handles allocation failures during receive. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False. */
    auto catch_error(std::bad_alloc const& _e, zpt::events::dispatcher::ptr _dispatcher) -> bool;
    /** @brief Handles expectation failures during receive. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False. */
    auto catch_error(zpt::failed_expectation const& _e, zpt::events::dispatcher::ptr _dispatcher)
      -> bool;
    /** @brief Checks whether or not a transport upgrade has been requested.
     * @param _received Incoming message.
     * @param _dispatcher The dispatcher to send upgrade response through, if applicable.
     * @return True if upgrade requested. */
    auto check_upgrade(zpt::message _received, zpt::events::dispatcher::ptr _dispatcher) -> bool;
    /** @brief Reads a message from the stream and triggers processing events.
     * @param _dispatcher Event dispatcher.
     * @return Event state. */
    auto operator()(zpt::events::dispatcher::ptr _dispatcher) -> zpt::events::state;

  protected:
    zpt::transports::engine::ptr __engine;
    zpt::polling::ptr __polling{ nullptr };
    zpt::stream __stream{ nullptr };
    std::list<zpt::event> __events;
};

/**
 * @brief Event operation for sending messages to a stream.
 *
 * Serializes and writes a message to a stream using the
 * appropriate transport protocol.
 */
class send {
  public:
    /**
     * @brief Constructs a send event for the given stream and message.
     * @param _polling I/O polling instance.
     * @param _stream Output stream.
     * @param _to_send Message to send.
     * @return void (constructors implicitly initialize the object).
     */
    send(zpt::polling::ptr _polling, zpt::stream _stream, zpt::message _to_send);
    send(zpt::events::send const& _rhs) = delete;
    send(zpt::events::send&& _rhs) = delete;
    /**
     * @brief Destructor.
     * @return void (destructors implicitly clean up the object).
     */
    virtual ~send();

    auto operator=(zpt::events::send const& _rhs) -> send& = delete;
    auto operator=(zpt::events::send&& _rhs) -> send& = delete;

    /**
     * @brief Stores dispatcher and polling references from initialization data.
     * @param init Event initialization data.
     * @return void
     */
    auto initialize(zpt::event_initialization& init) -> void;
    /** @brief Returns false (send events are never blocked).
     * @return False. */
    auto blocked() const -> bool;
    /** @brief Returns true (send events are always authorized).
     * @return True. */
    auto authorized() const -> bool;
    /** @brief Handles generic exceptions during send. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False. */
    auto catch_error(std::exception const& _e, zpt::events::dispatcher::ptr _dispatcher) -> bool;
    /** @brief Handles allocation failures during send. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False. */
    auto catch_error(std::bad_alloc const& _e, zpt::events::dispatcher::ptr _dispatcher) -> bool;
    /** @brief Handles expectation failures during send. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False. */
    auto catch_error(zpt::failed_expectation const& _e, zpt::events::dispatcher::ptr _dispatcher)
      -> bool;
    /** @brief Writes the message to the stream using the appropriate transport.
     * @param _dispatcher Event dispatcher.
     * @return Event state. */
    auto operator()(zpt::events::dispatcher::ptr _dispatcher) -> zpt::events::state;

  protected:
    zpt::polling::ptr __polling{ nullptr };
    zpt::stream __stream{ nullptr };
    zpt::message __to_send{ nullptr };
};

/**
 * @brief Abstract base class for message processing events.
 *
 * Subclass this to implement custom message handlers. The process
 * class manages the received message and prepares the response.
 *
 * @par Example
 * @code
 * class MyHandler : public zpt::events::process {
 * public:
 *     MyHandler(zpt::message msg) : process(msg) {}
 *
 *     bool blocked() const override { return false; }
 *
 *     zpt::events::state operator()(zpt::events::dispatcher::ptr d) override {
 *         // Process received()
 *         to_send()->body() = { "status", "ok" };
 *         return zpt::events::finish;
 *     }
 * };
 * @endcode
 */
class process {
  public:
    using ptr = std::shared_ptr<process>;
    friend class zpt::events::receive;

    /**
     * @brief Constructs a process event with the received message.
     * @param _received Received message.
     * @return void (constructors implicitly initialize the object).
     */
    process(zpt::message _received);
    /**
     * @brief Constructs a process event with the received message and call context.
     * @param _received Received message.
     * @param _context Call context.
     * @return void (constructors implicitly initialize the object).
     */
    process(zpt::message _received, zpt::call_context::ptr _context);
    process(zpt::events::process const& _rhs) = delete;
    process(zpt::events::process&& _rhs) = delete;
    /**
     * @brief Destructor. Sends the response if a stream is available.
     * @return void (destructors implicitly clean up the object).
     */
    virtual ~process();

    auto operator=(zpt::events::process const& _rhs) -> process& = delete;
    auto operator=(zpt::events::process&& _rhs) -> process& = delete;

    /**
     * @brief Returns the type of transport used to receive the message.
     * @return Transport type string.
     */
    virtual auto transport_type() const -> std::string const& final;
    /**
     * @brief Returns the underlying stream.
     * @return Input/output stream.
     */
    virtual auto stream() const -> zpt::stream final;
    /**
     * @brief Returns the received message.
     * @return Received message.
     */
    virtual auto received() const -> zpt::message const final;
    /**
     * @brief Returns the message to send as response.
     * @return Message to send.
     */
    virtual auto to_send() -> zpt::message final;
    /**
     * @brief Returns the call context for this process event.
     * @return Call context pointer.
     */
    virtual auto context() const -> zpt::call_context::ptr final;
    /**
     * @brief Sets the call context for this process event.
     * @param _context Call context pointer.
     * @return Reference to this process.
     */
    virtual auto context(zpt::call_context::ptr _context) -> process& final;

    /**
     * @brief Stores dispatcher, polling, and stream from initialization data.
     * @param init Event initialization data.
     * @return void
     */
    virtual auto initialize(zpt::event_initialization& init) -> void final;
    /**
     * @brief Returns true if processing is blocked waiting for something.
     * @return True if blocked.
     */
    virtual auto blocked() const -> bool;
    /**
     * @brief Returns true if the request is authorized. Default returns true.
     * @return True if authorized.
     */
    virtual auto authorized() const -> bool;
    /**
     * @brief Handles generic exceptions. Sends error response. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False.
     */
    virtual auto catch_error(std::exception const& _e, zpt::events::dispatcher::ptr _dispatcher)
      -> bool final;
    /**
     * @brief Handles allocation failures. Sends error response. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False. */
    virtual auto catch_error(std::bad_alloc const& _e, zpt::events::dispatcher::ptr _dispatcher)
      -> bool final;
    /** @brief Handles expectation failures. Sends error response. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False. */
    virtual auto catch_error(zpt::failed_expectation const& _e,
                             zpt::events::dispatcher::ptr _dispatcher) -> bool final;
    /** @brief Executes the message processing logic.
     * @param _dispatcher Event dispatcher.
     * @return Event state. */
    virtual auto operator()(zpt::events::dispatcher::ptr _dispatcher) -> zpt::events::state = 0;

  protected:
    zpt::events::dispatcher::ptr __dispatcher{ nullptr };
    zpt::polling::ptr __polling{ nullptr };
    zpt::stream __stream{ nullptr };
    zpt::message __received{ nullptr };
    zpt::message __to_send{ nullptr };
    zpt::call_context::ptr __context{ nullptr };
};
} // namespace events
} // namespace zpt

/**
 * @brief Concept constraining types to zpt::events::process subclasses.
 */
template<typename T>
concept ProcessOperation = std::is_base_of<zpt::events::process, T>::value;

namespace zpt {
namespace events {

/**
 * @brief Default message processor that discards messages.
 *
 * Used as the default handler when no other processor is registered.
 * Simply completes without sending a response.
 */
class discard : public zpt::events::process {
  public:
    using zpt::events::process::process;
    /**
     * @brief Destructor.
     * @return void (destructors implicitly clean up the object).
     */
    ~discard() = default;
    /**
     * @brief Returns false (discard events are never blocked).
     * @return False.
     */
    auto blocked() const -> bool;
    /**
     * @brief Completes without sending a response.
     * @param _dispatcher Event dispatcher.
     * @return Event state (finish).
     */
    auto operator()(zpt::events::dispatcher::ptr _dispatcher) -> zpt::events::state;
};

/**
 * @brief Event operation for making outbound calls.
 *
 * Sends a message to a remote endpoint and registers a callback
 * for handling the response.
 *
 * @tparam T ProcessOperation type for handling the response.
 *
 * @par Example
 * @code
 * auto request = transport->make_request();
 * request->performative(zpt::Get);
 * request->uri()["path"] = "/api/resource";
 *
 * dispatcher->trigger<zpt::events::call<MyResponseHandler>>(resolver, request);
 * @endcode
 */
template<ProcessOperation T = zpt::events::discard>
class call {
  public:
    using ptr = std::shared_ptr<process>;
    friend class zpt::events::receive;

    /**
     * @brief Constructs a call event with resolver, context, and outbound message.
     * @param _resolver Event resolver for finding the target handler.
     * @param _context Call context for handling the response.
     * @param _send Outbound message to send.
     * @return void (constructors implicitly initialize the object).
     */
    call(zpt::events::resolver _resolver, zpt::call_context::ptr _context, zpt::message _send);
    call(zpt::events::call<T> const& _rhs) = delete;
    call(zpt::events::call<T>&& _rhs) = delete;
    /**
     * @brief Destructor.
     * @return void (destructors implicitly clean up the object).
     */
    virtual ~call();

    auto operator=(zpt::events::call<T> const& _rhs) -> call& = delete;
    auto operator=(zpt::events::call<T>&& _rhs) -> call& = delete;

    /**
     * @brief Stores dispatcher and polling references from initialization data.
     * @param init Event initialization data.
     * @return void
     */
    auto initialize(zpt::event_initialization& init) -> void;
    /**
     * @brief Returns false (call events are never blocked).
     * @return False.
     */
    auto blocked() const -> bool;
    /**
     * @brief Returns true (call events are always authorized).
     * @return True.
     */
    auto authorized() const -> bool;
    /**
     * @brief Handles generic exceptions during call. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False.
     */
    auto catch_error(std::exception const& _e, zpt::events::dispatcher::ptr _dispatcher) -> bool;
    /** @brief Handles allocation failures during call. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False. */
    /**
     * @brief Handles allocation failures during call. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False.
     */
    auto catch_error(std::bad_alloc const& _e, zpt::events::dispatcher::ptr _dispatcher) -> bool;
    /**
     * @brief Handles expectation failures during call. Returns false.
     * @param _e Exception object.
     * @param _dispatcher Event dispatcher.
     * @return False.
     */
    auto catch_error(zpt::failed_expectation const& _e, zpt::events::dispatcher::ptr _dispatcher)
      -> bool;
    /**
     * @brief Resolves the target and sends the message (internally or externally).
     * @param _dispatcher Event dispatcher.
     * @return Event state.
     */
    auto operator()(zpt::events::dispatcher::ptr _dispatcher) -> zpt::events::state;

  private:
    zpt::events::dispatcher::ptr __dispatcher{ nullptr };
    zpt::events::resolver __resolver{ nullptr };
    zpt::polling::ptr __polling{ nullptr };
    zpt::message __to_send{ nullptr };
    zpt::call_context::ptr __context{ nullptr };
    unsigned int __resolved{ ::UNRESOLVED };
    unsigned int __tries{ 0 };

    /** @brief Resolves the target URI and records the routing decision in `__resolved`.
     * @return void. */
    auto resolve_uri() -> void;
    /** @brief Routes an internal call over the node's shared multiplexed `self` stream.
     *
     * Mutes the single `self` stream, enqueues the request on it, then unmutes. The reply
     * resolver is registered only on the first attempt (`__tries == 0`). Returns
     * `retrigger` when the stream is busy so the dispatcher re-queues the call.
     * @return Event state: `finish` on success, `retrigger` when the stream is busy. */
    auto call_internally() -> zpt::events::state;
    /** @brief Sends the message to an external node.
     *
     * Registers the reply resolver on the first attempt for transports that resolve
     * replies (`SYNCHRONOUS` or `MULTIPLEXED`). Opens and mutes a new socket stream if the
     * target is not already connected. Returns `retrigger` when the target stream is busy
     * so the dispatcher re-queues the send.
     * @return Event state: `finish` on success, `retrigger` when the stream is busy. */
    auto send_externally() -> zpt::events::state;
    /** @brief Publishes the message to pub/sub subscribers on an external node.
     *
     * No reply is expected for a publish, so no resolver is registered; `__tries` is only
     * bumped for symmetry with the other send paths.
     * @return Event state: `finish`. */
    auto publish_externally() -> zpt::events::state;
};

/**
 * @brief Default processor for call reply messages.
 *
 * Delivers the reply to the call_context so the caller can retrieve the response.
 */
class process_call_reply : public zpt::events::process {
  public:
    using zpt::events::process::process;
    /**
     * @brief Destructor.
     * @return void (destructors implicitly clean up the object).
     */
    ~process_call_reply() = default;
    /**
     * @brief Returns false (reply processing is never blocked).
     * @return False.
     */
    auto blocked() const -> bool;
    /**
     * @brief Delivers the reply to the call context.
     * @param _dispatcher Event dispatcher.
     * @return Event state.
     */
    auto operator()(zpt::events::dispatcher::ptr _dispatcher) -> zpt::events::state;
};
} // namespace events

/**
 * @brief Returns the global transport engine instance.
 * @param _config Optional configuration (used only on first call).
 * @return Reference to the global transport engine.
 */
auto TRANSPORT_ENGINE(zpt::json _config = json_null) -> zpt::transports::engine::ptr;

template<ProcessOperation T = zpt::events::process_call_reply>
auto make_call(zpt::events::resolver _resolver, zpt::message _to_send) -> zpt::call_context::ptr;
} // namespace zpt

template<ProcessOperation T>
zpt::events::call<T>::call(zpt::events::resolver _resolver,
                           zpt::call_context::ptr _context,
                           zpt::message _send)
  : __resolver{ _resolver }
  , __to_send{ _send }
  , __context{ _context } {
    if constexpr (std::is_same<T, zpt::events::discard>::value) {
        this->__to_send->header("X-Reply", "discard");
    }
    if (!this->__to_send->headers()("X-Conversation-ID")->ok()) {
        this->__to_send->headers()["X-Conversation-ID"] = zpt::uuid{}.to_string();
    }
    if (!this->__to_send->headers()("Content-type")->ok()) {
        this
          ->__to_send //
          ->header("Accept", "application/json")
          .header("Content-Type", "application/json");
    }
}

template<ProcessOperation T>
zpt::events::call<T>::~call() {}

template<ProcessOperation T>
auto zpt::events::call<T>::initialize(zpt::event_initialization& _init) -> void {
    auto _transport_init = reinterpret_cast<zpt::events::transport_event_init&>(_init);
    this->__dispatcher = _transport_init.__dispatcher.lock();
    this->__polling = _transport_init.__polling;
}

template<ProcessOperation T>
auto zpt::events::call<T>::blocked() const -> bool {
    return false;
}

template<ProcessOperation T>
auto zpt::events::call<T>::authorized() const -> bool {
    return true;
}

template<ProcessOperation T>
auto zpt::events::call<T>::catch_error(std::exception const&, zpt::events::dispatcher::ptr)
  -> bool {
    return false;
}

template<ProcessOperation T>
auto zpt::events::call<T>::catch_error(std::bad_alloc const&, zpt::events::dispatcher::ptr)
  -> bool {
    return false;
}

template<ProcessOperation T>
auto zpt::events::call<T>::catch_error(zpt::failed_expectation const&, zpt::events::dispatcher::ptr)
  -> bool {
    return false;
}

template<ProcessOperation T>
auto zpt::events::call<T>::operator()(zpt::events::dispatcher::ptr) -> zpt::events::state {
#ifndef PROPAGATE_EXCEPTION
    try {
#endif
        this->resolve_uri();
#ifndef PROPAGATE_EXCEPTION
    }
    catch (std::exception const& _e) {
        zlog("Error caught while sending message to `"
               << zpt::uri::to_string(this->__to_send->uri()) << "`: " << _e.what(),
             zpt::error);
        auto _reply = zpt::make_message<zpt::json_message>(this->__to_send, true);
        _reply->status(404);
        this->__context->reply(_reply);
        return zpt::events::abort;
    }
#endif

#ifndef PROPAGATE_EXCEPTION
    try {
#endif
        switch (this->__resolved) {
            case ::HAS_PUB_SUB: {
                return this->publish_externally();
            }
            case ::IS_SELF: {
                return this->call_internally();
            }
            default: {
                return this->send_externally();
            }
        }
#ifndef PROPAGATE_EXCEPTION
    }
    catch (std::exception const& _e) {
        zlog("Error caught while sending message to `"
               << zpt::uri::to_string(this->__to_send->uri()) << "`: " << _e.what(),
             zpt::error);
        auto _reply = zpt::make_message<zpt::json_message>(this->__to_send, true);
        _reply->status(503);
        this->__context->reply(_reply);
        return zpt::events::abort;
    }
#endif
    return zpt::events::finish;
}

template<ProcessOperation T>
auto zpt::events::call<T>::resolve_uri() -> void {
    if (this->__resolved != ::UNRESOLVED) { return; }

    auto& _uri = this->__to_send->uri();
    expect(_uri("path")->ok(), "Can't send a message without a resource path");
    zpt::normalise_uri(_uri);

    std::string _upgraded_from_scheme;
    if (_uri("scheme")->is_string()) {
        auto _transport = zpt::TRANSPORT_LAYER().get(_uri("scheme")->string());

        if (_transport->has_capability(zpt::transport_capability::PUB_SUB)) {
            this->__resolved = ::HAS_PUB_SUB;
            return;
        }
        if (_transport->has_capability(zpt::transport_capability::UPGRADED)) {
            _upgraded_from_scheme = _transport->upgraded_from();
        }
    }

    bool _is_self{ false };
    if (zpt::uri::scheme::has_option(_uri, "uuid")) { _uri["is_stream"] = true; }
    else if (!_uri("scheme")->ok() || !_uri("domain")->ok() || !_uri("port")->ok()) {
        auto _found = this->__resolver->search(
          std::format("/{}{}",
                      zpt::ontology::to_str(this->__to_send->performative()),
                      _uri("raw_path")->string()));
        expect(_found->ok() && _found->size() != 0,
               "Couldn't find a provider of '" << _uri("raw_path")->string());

        for (auto&& [_, __, _service] : _found) {
            if ((_is_self = (_service("provider_id") == zpt::IDENTITY()("_id")))) { break; }
        }

        if (!_is_self) {
            auto _provider = this->__resolver->get_provider(_found(0)("provider_id")->string());
            expect(_provider->ok() && _provider->size() != 0,
                   "Couldn't find a provider of '" << _uri("path")->string());
            if (!_uri("scheme")->ok()) { _uri["scheme"] = _provider(0)("protocols")("default"); }
            auto _scheme =
              _upgraded_from_scheme.empty() ? _uri("scheme")->string() : _upgraded_from_scheme;

            auto _info = _provider(0)("protocols")("registered")(_scheme);
            if (_info("public")->ok()) { _info = _info("public"); }
            expect(_info("address")->ok(),
                   "Provider " << _found(0)("provider_id") << " doesn't define an address for '"
                               << _scheme << "' transport");
            expect(_info("port")->ok(),
                   "Provider " << _found(0)("provider_id") << " doesn't define a port for '"
                               << _scheme << "' transport");

            _uri["domain"] = _info("address");
            _uri["port"] = _info("port");
            _uri["options"] = _info("options");
            if (_upgraded_from_scheme.empty() && _info("path")->is_array()) {
                (**_uri["path"]->array())
                  .insert((**_uri["path"]->array()).begin(),
                          (**_info("path")->array()).begin(),
                          (**_info("path")->array()).end());
                _uri["raw_path"] = zpt::uri::path::to_string(_uri);
            }
        }
    }

    this->__resolved = _is_self ? ::IS_SELF : ::IS_EXTERNAL;
}

template<ProcessOperation T>
auto zpt::events::call<T>::call_internally() -> zpt::events::state {
    if (this->__tries == 0) {
        this->__resolver->add(this->__to_send, this->__context, zpt::events::make_callback<T>);
    }
    ++this->__tries;

    auto _stream = this->__polling->mute(zpt::IDENTITY_STREAM_DATA());
    if (_stream == nullptr) { return zpt::events::retrigger; }

    auto _transport = zpt::TRANSPORT_LAYER() //
                        .get("self");
    try {
        _transport->send(_stream, this->__to_send);
    }
    catch (zpt::failed_expectation const& _e) {
        this->__polling->unmute(_stream);
        return zpt::events::retrigger;
    }

    this->__polling->unmute(_stream);
    return zpt::events::finish;
}

template<ProcessOperation T>
auto zpt::events::call<T>::send_externally() -> zpt::events::state {
    auto& _uri = this->__to_send->uri();
    auto _scheme = _uri("scheme")->string();
    auto _transport = zpt::TRANSPORT_LAYER() //
                        .get(_scheme);

    if (this->__tries == 0) {
        if (_transport->has_capability(zpt::transport_capability::SYNCHRONOUS) ||
            _transport->has_capability(zpt::transport_capability::MULTIPLEXED)) {
            this->__resolver->add(this->__to_send, this->__context, zpt::events::make_callback<T>);
        }
    }
    ++this->__tries;

    zpt::stream _stream{ nullptr };
    if (_uri("is_stream") == true) {
        try {
            _stream = this->__polling->mute(zpt::uuid{ _uri("domain")->string() });
            if (_stream == nullptr) { return zpt::events::retrigger; }
        }
        catch (zpt::NoSuchElementException const& _e) {
            auto _reply = zpt::make_message<zpt::json_message>(this->__to_send, true);
            _reply->status(503);
            this->__context->reply(_reply);
            return zpt::events::abort;
        }
    }
    else {
        auto _host = _uri("domain")->string();
        auto _port = _uri("port")->integer();
        try {
            _stream = this->__polling->mute(
              std::format("{}://{}:{}", zpt::uri::scheme::to_string(_uri), _host, _port));
            if (_stream == nullptr) { return zpt::events::retrigger; }
        }
        catch (zpt::NoSuchElementException const& _e) {
            auto& _ssl_conf = zpt::GLOBAL_CONFIG()("transport")("ssl");
            auto _ca_file = static_cast<std::string>(_ssl_conf("ca_file"));
            auto _ca_dir = static_cast<std::string>(_ssl_conf("ca_dir"));
            _stream = zpt::make_stream<zpt::socketstream>(_scheme,
                                                          _host,
                                                          _port,
                                                          zpt::uri::scheme::is_encrypted(_uri),
                                                          IPPROTO_TCP,
                                                          _ca_file,
                                                          _ca_dir);
            if (!this
                   ->__polling //
                   ->listen_on(_stream)
                   .mute(_stream)) {
                return zpt::events::retrigger;
            }
        }
    }

    try {
        _transport->send(_stream, this->__to_send);
    }
    catch (zpt::failed_expectation const& _e) {
        this->__polling->unmute(_stream);
        return zpt::events::retrigger;
    }

    this->__polling->unmute(_stream);
    return zpt::events::finish;
}

template<ProcessOperation T>
auto zpt::events::call<T>::publish_externally() -> zpt::events::state {
    ++this->__tries;
    auto _transport = zpt::TRANSPORT_LAYER() //
                        .get(this->__to_send->uri()("scheme")->string());
    _transport->publish(this->__to_send);
    return zpt::events::finish;
}

template<ProcessOperation T>
auto zpt::make_call(zpt::events::resolver _resolver, zpt::message _to_send)
  -> zpt::call_context::ptr {
    static_assert(std::is_base_of<zpt::events::process_call_reply, T>::value ||
                    std::is_same<zpt::events::discard, T>::value,
                  "Call reply event handler must be derived from `zpt::event::process_call_reply` "
                  "or be `zpt::events::discard`");
    auto _context = zpt::allocate_shared<zpt::call_context>();
    zpt::TRANSPORT_ENGINE() //
      ->dispatcher()
      ->trigger<zpt::events::call<T>>(_resolver, _context, _to_send);
    return _context;
}
