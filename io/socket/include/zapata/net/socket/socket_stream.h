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

/**
 * @file socket_stream.h
 * @brief TCP/Unix socket stream buffer and iostream wrapper.
 *
 * Provides std::iostream-compatible streams backed by TCP sockets (with
 * optional SSL/TLS) and Unix domain sockets. Includes both client
 * (socketstream) and server (serversocketstream) variants.
 *
 * @see zpt::socketstream
 * @see zpt::serversocketstream
 */

#pragma once

#include <arpa/inet.h>
#include <cstring>
#include <errno.h>
#include <fcntl.h>
#include <iostream>
#include <istream>
#include <memory>
#include <netdb.h>
#include <netinet/in.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/ssl.h>
#include <openssl/tls1.h>
#include <openssl/x509.h>

#if !defined(OPENSSL_VERSION_MAJOR) || OPENSSL_VERSION_MAJOR < 3 || OPENSSL_VERSION_MAJOR > 4
#error "the TLS RSA-2048 key policy requires OpenSSL versions 3 and 4"
#endif
#include <ostream>
#include <poll.h>
#include <streambuf>
#include <strings.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <zapata/base/expect.h>
#include <zapata/base/sentry.h>
#include <zapata/crypto/pqc.h>
#include <zapata/crypto/rsa.h>
#include <zapata/exceptions/ClosedException.h>
#include <zapata/log/log.h>
#include <zapata/streams.h>
#include <zapata/text/convert.h>
#include <zapata/text/manip.h>

#define UNIXPROTO_RAW -2

namespace zpt {
using sockaddr_t = struct sockaddr;
using sockaddrin_t = struct sockaddr_in;
using sockaddrun_t = struct sockaddr_un;

constexpr char const* ADDR_ANONYMOUS = "";
constexpr bool NO_SSL = false;
constexpr bool USE_SSL = true;
constexpr int INVALID_FD = -1;
constexpr int INVALID_PORT = 0;
constexpr int INVALID_PROTOCOL = -1;

/**
 * @brief Returns a human-readable SSL error description.
 * @param _ssl The SSL pointer.
 * @param _ret The SSL result code.
 * @return A human-readable error description string.
 */
auto ssl_error_print(SSL* _ssl, int _ret) -> std::string;
/**
 * @brief Returns a human-readable SSL error description for a given error code.
 * @param _error The OpenSSL error code (defaults to the last error if 0).
 * @return A human-readable error description string.
 */
auto ssl_error_print(unsigned long _error = 0) -> std::string;
/**
 * @brief Tests if an IP address is a multicast address.
 * @param _ip The IP address string to test.
 * @return True if the IP is in the multicast range (224.0.0.0/4).
 */
auto is_multicast_address(std::string const& _ip) -> bool;
auto bind_to_address(zpt::sockaddrin_t& _to_bind, std::string const& _address) -> bool;

/**
 * @brief Stream buffer backed by a network socket.
 *
 * Wraps a TCP, UDP, or Unix domain socket file descriptor as a
 * std::basic_streambuf, enabling standard C++ stream I/O over sockets.
 * Supports optional SSL/TLS encryption.
 *
 * @tparam Char Character type (typically char or wchar_t).
 *
 * @see zpt::basic_socketstream
 */
template<typename Char>
class basic_socketbuf : public std::basic_streambuf<Char> {
  public:
    using __char_type = Char;
    using __buf_type = std::basic_streambuf<__char_type>;
    using __stream_type = std::basic_ostream<__char_type>;
    using __int_type = typename __buf_type::int_type;
    using __traits_type = typename std::basic_streambuf<Char>::traits_type;

    /**
     * @brief Constructs an empty socket buffer.
     * @return void (constructors implicitly initialize the object).
     */
    basic_socketbuf();
    /**
     * @brief Destructor. Closes the socket and frees SSL resources.
     * @return void (destructors implicitly clean up the object).
     */
    virtual ~basic_socketbuf();

    /**
     * @brief Returns the underlying socket file descriptor.
     * @return The socket file descriptor.
     */
    auto get_socket() -> int;
    /**
     * @brief Sets the socket file descriptor and configures socket options.
     * @param _sock Socket file descriptor.
     * @return void
     */
    auto set_socket(int _sock) -> void;
    /**
     * @brief Configures SSL/TLS context and initiates handshake.
     * @param _ctx SSL context to use.
     * @param _is_server Whether or not the context belongs to a server socket.
     * @return void
     */
    auto set_context(SSL_CTX* _ctx, bool _is_server = false) -> void;
    /**
     * @brief Retrieves the underlying SSL object, responsible for decrypting received data.
     * @return A pointer to the SSL object or `nullptr` in case the socket isn't secure.
     */
    auto get_ssl() -> SSL*;
    /**
     * @brief Sets the protocol (IPPROTO_TCP, IPPROTO_UDP, or UNIXPROTO_RAW).
     * @param _protocol Protocol type.
     * @return void
     */
    auto set_protocol(short _protocol) -> void;
    /**
     * @brief Returns the local socket address.
     * @return Reference to local sockaddr structure.
     */
    auto address() -> zpt::sockaddr_t&;
    /**
     * @brief Returns the peer socket address (UDP only).
     * @return Reference to peer sockaddr structure.
     */
    auto peer() -> zpt::sockaddr_t&;
    /**
     * @brief Returns whether SSL is enabled.
     * @return Reference to SSL enabled flag.
     */
    auto ssl() -> bool&;
    /**
     * @brief Returns the remote hostname or Unix socket path.
     * @return Reference to host string.
     */
    auto host() -> std::string&;
    /**
     * @brief Returns the remote port number.
     * @return Reference to port number.
     */
    auto port() -> int&;
    /**
     * @brief Returns the CA certificate file used to verify the TLS peer.
     * @return Reference to the CA file path (empty when unset).
     */
    auto ca_file() -> std::string&;
    /**
     * @brief Returns the CA certificate directory used to verify the TLS peer.
     * @return Reference to the CA directory path (empty when unset).
     */
    auto ca_dir() -> std::string&;
    /**
     * @brief Returns the socket protocol.
     * @return Protocol type (IPPROTO_TCP, IPPROTO_UDP, UNIXPROTO_RAW).
     */
    auto protocol() -> short;
    /**
     * @brief Returns the socket timeout in milliseconds.
     * @return Reference to timeout value.
     */
    auto timeout() -> unsigned long long&;
    /**
     * @brief Returns the last error code.
     * @return Reference to error code.
     */
    auto error_code() -> unsigned int&;
    /**
     * @brief Returns the last error description.
     * @return Reference to error description string.
     */
    auto error_string() -> std::string&;
    /**
     * @brief Returns true if the socket is in a valid state.
     * @return True if socket is valid and ready.
     */
    virtual auto __good() -> bool;

  protected:
    static constexpr int char_size = sizeof(__char_type);
    static constexpr int SIZE = 4096;
    __char_type obuf[SIZE] = { 0 };
    __char_type ibuf[SIZE] = { 0 };

    int __sock{ INVALID_FD };
    bool __ssl{ false };
    std::unique_ptr<zpt::sockaddr_t> __server{ nullptr };
    std::unique_ptr<zpt::sockaddr_t> __peer{ nullptr };
    std::string __host;
    int __port{ INVALID_PORT };
    std::string __ca_file;
    std::string __ca_dir;
    short __protocol{ INVALID_PROTOCOL };
    SSL* __sslstream{ nullptr };
    SSL_CTX* __context{ nullptr };
    bool __is_server_context{ false };
    unsigned long long __timeout{ 0 };
    unsigned int __error_code{ 0 };
    std::string __error_string;

    virtual auto output_buffer() -> __int_type;
    virtual auto overflow(__int_type c) -> __int_type override;
    virtual auto sync() -> int override;
    virtual auto underflow() -> __int_type override;

  private:
    auto output_buffer_ip() -> __int_type;
    auto output_buffer_udp() -> __int_type;
    auto output_buffer_ssl() -> __int_type;
    auto underflow_ip() -> __int_type;
    auto underflow_udp() -> __int_type;
    auto underflow_ssl() -> __int_type;
    auto report_error() -> void;
    auto report_ssl_error() -> void;
};

using socketbuf = basic_socketbuf<char>;

/**
 * @brief iostream wrapper around a network socket.
 *
 * Provides bidirectional stream I/O over TCP, UDP, or Unix domain sockets
 * with optional SSL/TLS encryption. Can connect to remote hosts or wrap
 * an existing socket file descriptor.
 *
 * @tparam Char Character type (typically char or wchar_t).
 *
 * @par Example
 * @code
 * // TCP connection
 * zpt::socketstream sock("example.com", 8080, zpt::NO_SSL, IPPROTO_TCP);
 * sock << "GET / HTTP/1.1\r\n\r\n" << std::flush;
 *
 * // Unix domain socket
 * zpt::socketstream unix_sock("/var/run/app.sock");
 * @endcode
 *
 * @see zpt::basic_serversocketstream
 */
template<typename Char>
class basic_socketstream : public std::basic_iostream<Char> {
  public:
    using __char_type = Char;
    using __stream_type = std::basic_iostream<__char_type>;
    using __buf_type = basic_socketbuf<__char_type>;

    /**
     * @brief Default constructor (unconnected).
     * @return void (constructors implicitly initialize the object).
     */
    basic_socketstream();
    /**
     * @brief Wraps an existing TCP socket with address info.
     * @param s Socket file descriptor.
     * @param _address Address information.
     * @param _ssl Whether SSL is enabled.
     * @param _protocol Socket protocol.
     * @return void (constructors implicitly initialize the object).
     */
    basic_socketstream(int s, zpt::sockaddrin_t const& _address, bool _ssl, short _protocol);
    /**
     * @brief Connects to a remote host.
     * @param _host Hostname or IP address.
     * @param _port Port number.
     * @param _ssl Whether to use SSL/TLS.
     * @param _protocol Socket protocol (IPPROTO_TCP or IPPROTO_UDP).
     * @param _ca_file Optional CA certificate file for TLS peer verification.
     * @param _ca_dir Optional CA certificate directory for TLS peer verification.
     * @return void (constructors implicitly initialize the object).
     */
    basic_socketstream(std::string const& _host,
                       std::uint16_t _port,
                       bool _ssl,
                       short _protocol,
                       std::string const& _ca_file = {},
                       std::string const& _ca_dir = {});
    /**
     * @brief Creates a UDP client socket.
     * @param _ssl Whether to use SSL/TLS.
     * @param _protocol Socket protocol (must be IPPROTO_UDP).
     * @return void (constructors implicitly initialize the object).
     */
    basic_socketstream(bool _ssl, short _protocol);
    /**
     * @brief Wraps an existing Unix domain socket.
     * @param s Socket file descriptor.
     * @param _address Unix socket address.
     * @return void (constructors implicitly initialize the object).
     */
    basic_socketstream(int s, zpt::sockaddrun_t const& _address);
    /**
     * @brief Connects to a Unix domain socket by path.
     * @param _path Filesystem path to the socket.
     * @return void (constructors implicitly initialize the object).
     */
    basic_socketstream(std::string const& _path);
    basic_socketstream(const basic_socketstream&) = delete;
    basic_socketstream(basic_socketstream&&) = delete;
    /**
     * @brief Destructor. Closes the socket connection.
     * @return void (destructors implicitly clean up the object).
     */
    virtual ~basic_socketstream();

    auto operator=(const basic_socketstream&) -> basic_socketstream& = delete;
    auto operator=(basic_socketstream&&) -> basic_socketstream& = delete;

    /**
     * @brief Implicit conversion to the socket file descriptor.
     * @return Socket file descriptor value.
     */
    operator int();
    /**
     * @brief Returns a URI representation (e.g., "tcp://host:port").
     * @return URI string representation.
     */
    operator std::string();

    /**
     * @brief Sets the peer address for UDP communication.
     * @param address Peer address.
     * @param port Peer port.
     * @return void
     */
    auto set_peer(std::string const& address, int port) -> void;

    /**
     * @brief Returns whether SSL is enabled.
     * @return Reference to SSL enabled flag.
     */
    auto ssl() -> bool&;
    /**
     * @brief Retrieves the underlying SSL object, responsible for decrypting received data.
     * @return A pointer to the SSL object or `nullptr` in case the socket isn't secure.
     */
    auto get_ssl() -> SSL*;
    /**
     * @brief Returns the remote hostname.
     * @return Reference to hostname string.
     */
    auto host() -> std::string&;
    /**
     * @brief Returns the remote port.
     * @return Reference to port number.
     */
    auto port() -> int&;
    /**
     * @brief Returns the socket protocol.
     * @return Protocol type.
     */
    auto protocol() -> short;
    /**
     * @brief Assigns a raw socket file descriptor (no SSL).
     * @param _sockfd Socket file descriptor.
     * @return void
     */
    auto assign(int _sockfd) -> void;
    /**
     * @brief Assigns a raw socket file descriptor with SSL context.
     * @param _sockfd Socket file descriptor.
     * @param _ctx SSL context for encryption.
     * @return void
     */
    auto assign(int _sockfd, SSL_CTX* _ctx) -> void;
    /**
     * @brief Closes the socket connection.
     * @return void
     */
    auto close() -> void;
    /**
     * @brief Returns true if the socket is open and valid.
     * @return True if socket is open.
     */
    auto is_open() -> bool;
    /**
     * @brief Returns true if data is available for reading.
     * @return True if data is ready.
     */
    auto ready() -> bool;
    /**
     * @brief Returns true if an error has occurred.
     * @return True if error occurred.
     */
    auto is_error() -> bool;
    /**
     * @brief Returns the last error code.
     * @return Reference to error code.
     */
    auto error_code() -> unsigned int&;
    /**
     * @brief Returns the last error description.
     * @return Reference to error description string.
     */
    auto error_string() -> std::string&;
    /**
     * @brief Opens a TCP/UDP connection to a remote host.
     * @param _host Hostname or IP address.
     * @param _port Port number.
     * @param _ssl Whether to use SSL/TLS.
     * @param _protocol IPPROTO_TCP or IPPROTO_UDP.
     * @param _ca_file Optional CA certificate file for TLS peer verification.
     * @param _ca_dir Optional CA certificate directory for TLS peer verification.
     * @return True on success.
     */
    auto open(std::string const& _host,
              std::uint16_t _port,
              bool _ssl = false,
              short _protocol = IPPROTO_TCP,
              std::string const& _ca_file = {},
              std::string const& _ca_dir = {}) -> bool;
    /**
     * @brief Opens a Unix domain socket connection.
     * @param _path Filesystem path to the socket.
     * @return True on success.
     */
    auto open(std::string const& _path) -> bool;

  protected:
    __buf_type __buf;
    bool __is_error{ false };
    bool __is_accepted{ false };

  private:
    auto open_ip() -> bool;
    auto open_udp() -> bool;
    auto open_ssl() -> bool;
    auto report_error() -> void;
    auto report_ssl_error() -> void;
    auto extract_ip() -> void;
};

using socketstream = zpt::basic_socketstream<char>;

/**
 * @brief Server-side socket that listens for incoming connections.
 *
 * Binds to a TCP port or Unix domain socket path and accepts incoming
 * client connections, returning them as zpt::stream instances.
 *
 * @tparam Char Character type (typically char or wchar_t).
 *
 * @par Example
 * @code
 * zpt::serversocketstream server(8080);
 * while (server->is_open()) {
 *     auto client = server->accept();
 *     // Handle client connection...
 * }
 * @endcode
 *
 * @see zpt::basic_socketstream
 */
template<typename Char>
class basic_serversocketstream {
  public:
    /**
     * @brief Default constructor (unbound).
     * @return void (constructors implicitly initialize the object).
     */
    basic_serversocketstream();
    /**
     * @brief Binds to a TCP port.
     * @param _transport Transport scheme.
     * @param _address Bind address.
     * @param _port Port number.
     * @return void (constructors implicitly initialize the object).
     */
    basic_serversocketstream(std::string const& _transport,
                             std::string const& _address,
                             std::uint16_t _port);
    /**
     * @brief Binds to a Unix domain socket path.
     * @param _transport Transport scheme.
     * @param _path Filesystem path for the socket.
     * @return void (constructors implicitly initialize the object).
     */
    basic_serversocketstream(std::string const& _transport, std::string const& _path);
    /**
     * @brief Destructor. Closes the server socket.
     * @return void (destructors implicitly clean up the object).
     */
    virtual ~basic_serversocketstream();

    /**
     * @brief Returns a URI representation (e.g., "tcp://host:port").
     * @return URI string representation.
     */
    virtual operator std::string();
    /**
     * @brief Closes the server socket.
     * @return void
     */
    auto close() -> void;
    /**
     * @brief Returns true if the server socket is open.
     * @return True if server socket is open.
     */
    auto is_open() -> bool;
    /**
     * @brief Returns true if a connection is pending.
     * @return True if connection is pending.
     */
    auto ready() -> bool;
    /**
     * @brief Binds to a TCP port and starts listening.
     * @param _address Address to bind to.
     * @param _port Port number to bind to.
     * @return True on success.
     */
    auto bind(std::string const& _address, std::uint16_t _port) -> bool;
    /**
     * @brief Binds to a Unix domain socket path and starts listening.
     * @param _path Filesystem path for the socket.
     * @return True on success.
     */
    auto bind(std::string const& _path) -> bool;
    /**
     * @brief Accepts an incoming connection.
     * @return Stream wrapping the new client connection.
     * @throws zpt::ClosedException If the server socket is closed.
     */
    virtual auto accept() -> zpt::stream;

  protected:
    int __sockfd{ INVALID_FD };
    short __protocol{ INVALID_PROTOCOL };
    std::string __address{ "" };
    std::string __path{ "" };
    std::uint16_t __port{ INVALID_PORT };
    std::string __transport{ "" };
};

/**
 * @brief SSL/TLS server-side socket that listens for incoming connections.
 *
 * Mirrors zpt::basic_serversocketstream but terminates TLS. The constructor
 * binds the TCP socket (via the base class) and loads a PEM certificate/key
 * pair into an SSL_CTX; accept() runs the server-side handshake (SSL_accept)
 * against the raw accepted socket descriptor before returning the established
 * connection as a zpt::stream.
 *
 * @tparam Char Character type (typically char or wchar_t).
 *
 * @see zpt::basic_serversocketstream
 */
template<typename Char>
class basic_ssl_serversocketstream : public zpt::basic_serversocketstream<Char> {
  public:
    /**
     * @brief Binds to a TCP port and loads the TLS certificate/key.
     * @param _transport Transport scheme.
     * @param _address Bind address.
     * @param _port Port number.
     * @param _cert_file Path to the PEM certificate (chain) file.
     * @param _key_file Path to the PEM private key file.
     * @return void (constructors implicitly initialize the object).
     */
    basic_ssl_serversocketstream(std::string const& _transport,
                                 std::string const& _address,
                                 std::uint16_t _port,
                                 std::string const& _cert_file,
                                 std::string const& _key_file);
    /**
     * @brief Destructor. Releases the SSL context.
     * @return void (destructors implicitly clean up the object).
     */
    virtual ~basic_ssl_serversocketstream();

    /**
     * @brief Returns a URI representation (e.g., "tcp://host:port").
     * @return URI string representation.
     */
    operator std::string() override;
    /**
     * @brief Accepts an incoming connection and completes the TLS handshake.
     * @return Stream wrapping the new, TLS-established client connection.
     * @throws zpt::ClosedException If the server socket is closed or the handshake fails.
     */
    auto accept() -> zpt::stream override;

  protected:
    SSL_CTX* __context{ nullptr };
};

/**
 * @brief Shared-pointer wrapper for basic_serversocketstream<char>.
 *
 * Provides copyable/movable semantics for server sockets via
 * internal shared_ptr ownership.
 */
class serversocketstream {
  public:
    /**
     * @brief Default constructor (unbound).
     * @return void (constructors implicitly initialize the object).
     */
    serversocketstream();
    /**
     * @brief Binds to a TCP port.
     * @param _transport Transport scheme.
     * @param _address Bind address.
     * @param _port Port number.
     * @param _cert_file Path to the PEM certificate (chain) file.
     * @param _key_file Path to the PEM private key file.
     * @return void (constructors implicitly initialize the object).
     */
    serversocketstream(std::string const& _transport,
                       std::string const& _address,
                       std::uint16_t _port,
                       std::string const& _cert_file = {},
                       std::string const& _key_file = {});
    /**
     * @brief Binds to a Unix domain socket path.
     * @param _transport Transport scheme.
     * @param _path Filesystem path for the socket.
     * @return void (constructors implicitly initialize the object).
     */
    serversocketstream(std::string const& _transport, std::string const& _path);
    serversocketstream(const serversocketstream& _rhs);
    serversocketstream(serversocketstream&& _rhs);
    virtual ~serversocketstream() = default;

    auto operator=(const zpt::serversocketstream& _rhs) -> zpt::serversocketstream&;
    auto operator=(zpt::serversocketstream&& _rhs) -> zpt::serversocketstream&;

    /**
     * @brief Access the underlying server socket.
     * @return Pointer to the underlying server socket.
     */
    auto operator->() -> zpt::basic_serversocketstream<char>*;
    /**
     * @brief Dereference the underlying server socket.
     * @return Reference to the underlying server socket.
     */
    auto operator*() -> zpt::basic_serversocketstream<char>&;

  private:
    std::shared_ptr<zpt::basic_serversocketstream<char>> __underlying;
};

#define CRLF "\r\n"
} // namespace zpt

template<typename Char>
zpt::basic_socketbuf<Char>::basic_socketbuf()
  : __sock(INVALID_FD)
  , __ssl(false)
  , __port(INVALID_PORT)
  , __protocol(INVALID_PROTOCOL)
  , __sslstream(nullptr)
  , __context(nullptr)
  , __timeout(0)
  , __error_code(0)
  , __error_string("") {
    __buf_type::setp(obuf, obuf + (SIZE - 1));
    __buf_type::setg(ibuf, ibuf, ibuf);
}

template<typename Char>
zpt::basic_socketbuf<Char>::~basic_socketbuf() {
    try {
        this->sync();
    }
    catch (...) {
    }
    if (this->__sslstream != nullptr) {
        SSL_free(this->__sslstream);
        if (!this->__is_server_context) { SSL_CTX_free(this->__context); }
    }
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::set_socket(int _sock) -> void {
    this->__sock = _sock;
    if (_sock != INVALID_FD) {
        auto iOption = 1;
        setsockopt(this->__sock, SOL_SOCKET, SO_KEEPALIVE, (const char*)&iOption, sizeof(int));
        struct linger a;
        a.l_onoff = 1;
        a.l_linger = 5;
        setsockopt(this->__sock, SOL_SOCKET, SO_LINGER, (char*)&a, sizeof a);
        if (this->__timeout) {
            struct timeval _tv;
            _tv.tv_sec = 5;
            _tv.tv_usec = 0;
            setsockopt(
              this->__sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&_tv, sizeof(struct timeval));
        }
    }
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::get_socket() -> int {
    return this->__sock;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::set_context(SSL_CTX* _ctx, bool _is_server) -> void {
    this->__ssl = true;
    this->__context = _ctx;
    this->__sslstream = SSL_new(_ctx);
    this->__is_server_context = _is_server;
    SSL_set_fd(this->__sslstream, this->__sock);
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::get_ssl() -> SSL* {
    return this->__sslstream;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::set_protocol(short _protocol) -> void {
    this->__protocol = _protocol;
    switch (this->__protocol) {
        case IPPROTO_UDP: {
            this->__peer.reset((zpt::sockaddr_t*)new zpt::sockaddrin_t());
            [[fallthrough]];
        }
        case IPPROTO_TCP: {
            this->__server.reset((zpt::sockaddr_t*)new zpt::sockaddrin_t());
            break;
        }
        case UNIXPROTO_RAW: {
            this->__server.reset((zpt::sockaddr_t*)new zpt::sockaddrun_t());
            break;
        }
    }
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::address() -> zpt::sockaddr_t& {
    return *this->__server.get();
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::peer() -> zpt::sockaddr_t& {
    return *this->__peer.get();
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::ssl() -> bool& {
    return this->__ssl;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::host() -> std::string& {
    return this->__host;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::port() -> int& {
    return this->__port;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::ca_file() -> std::string& {
    return this->__ca_file;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::ca_dir() -> std::string& {
    return this->__ca_dir;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::protocol() -> short {
    return this->__protocol;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::timeout() -> unsigned long long& {
    return this->__timeout;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::error_code() -> unsigned int& {
    return this->__error_code;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::error_string() -> std::string& {
    return this->__error_string;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::__good() -> bool {
    return this->__sock != INVALID_FD &&
           (!this->__ssl ||
            (this->__ssl && this->__sslstream != nullptr && this->__context != nullptr));
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::output_buffer() -> __int_type {
    if (!__good()) { return __traits_type::eof(); }

    if (!this->__ssl) {
        switch (protocol()) {
            case IPPROTO_TCP: {
                return this->output_buffer_ip();
            }
            case IPPROTO_UDP: {
                return this->output_buffer_udp();
            }
            case UNIXPROTO_RAW: {
                return this->output_buffer_ip();
            }
            default: {
                return __traits_type::eof();
            }
        }
    }
    else { return this->output_buffer_ssl(); }
    return __traits_type::eof();
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::overflow(__int_type c) -> __int_type {
    if (c != __traits_type::eof()) {
        *__buf_type::pptr() = c;
        __buf_type::pbump(1);
    }

    if (this->output_buffer() == __traits_type::eof()) { return __traits_type::eof(); }
    return c;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::sync() -> int {
    if (output_buffer() == __traits_type::eof()) { return __traits_type::eof(); }
    return 0;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::underflow() -> __int_type {
    if (__buf_type::gptr() < __buf_type::egptr()) {
        return __traits_type::to_int_type(*__buf_type::gptr());
    }

    if (!__good()) { return __traits_type::eof(); }

    if (!this->__ssl) {
        switch (protocol()) {
            case IPPROTO_TCP: {
                return this->underflow_ip();
            }
            case IPPROTO_UDP: {
                return this->underflow_udp();
            }
            case UNIXPROTO_RAW: {
                return this->underflow_ip();
            }
        }
    }
    else { return this->underflow_ssl(); }
    return __traits_type::eof();
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::output_buffer_ip() -> __int_type {
    auto _num = __buf_type::pptr() - __buf_type::pbase();
    if (_num == 0) { return 0; }
    auto _actually_written = -1;
    if ((_actually_written = ::send(
           this->__sock, reinterpret_cast<char*>(obuf), _num * char_size, MSG_NOSIGNAL)) < 0) {
        this->report_error();
    }
    __buf_type::pbump(-_actually_written);
    return _actually_written;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::output_buffer_udp() -> __int_type {
    auto _num = __buf_type::pptr() - __buf_type::pbase();
    auto _actually_written = -1;
    if ((_actually_written = ::sendto(this->__sock,
                                      reinterpret_cast<char*>(obuf),
                                      _num * char_size,
                                      0,
                                      (struct sockaddr*)this->__peer.get(),
                                      sizeof(*this->__peer.get()))) < 0) {
        this->report_error();
    }
    __buf_type::pbump(-_actually_written);
    return _actually_written;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::output_buffer_ssl() -> __int_type {
    auto _num = __buf_type::pptr() - __buf_type::pbase();
    if (_num == 0) { return 0; }
    auto _actually_written = 0;
    bool _want_write{ false };

    do {
        auto _written = 0;
        _want_write = false;

        if ((_written = SSL_write(this->__sslstream,
                                  reinterpret_cast<char*>(obuf),
                                  (_num - _actually_written) * char_size)) < 0) {
            auto _error = SSL_get_error(this->__sslstream, _written);
            _want_write = (_error == SSL_ERROR_WANT_WRITE);
            if (!_want_write) { this->report_ssl_error(); }
            break;
        }

        if (_written > 0) { _actually_written += _written; }
    } while (_actually_written < _num && _want_write);

    __buf_type::pbump(-_actually_written);
    return _actually_written;
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::underflow_ip() -> __int_type {
    auto _actually_read = -1;
    if ((_actually_read =
           ::recv(this->__sock, reinterpret_cast<char*>(ibuf), SIZE * char_size, 0)) < 0) {
        this->report_error();
    }
    if (_actually_read == 0) { return __traits_type::eof(); }
    __buf_type::setg(ibuf, ibuf, ibuf + _actually_read);
    return __traits_type::to_int_type(*__buf_type::gptr());
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::underflow_udp() -> __int_type {
    auto _actually_read = -1;
    socklen_t _peer_addr_len = sizeof(*this->__peer.get());
    if ((_actually_read = ::recvfrom(this->__sock,
                                     reinterpret_cast<char*>(ibuf),
                                     SIZE * char_size,
                                     0,
                                     (struct sockaddr*)this->__peer.get(),
                                     &_peer_addr_len)) < 0) {
        this->report_error();
    }
    if (_actually_read == 0) { return __traits_type::eof(); }
    __buf_type::setg(ibuf, ibuf, ibuf + _actually_read);
    return __traits_type::to_int_type(*__buf_type::gptr());
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::underflow_ssl() -> __int_type {
    auto _actually_read = 0;
    bool _want_read{ false };

    do {
        _want_read = false;
        auto _read = 0;

        if ((_read = SSL_read(this->__sslstream, reinterpret_cast<char*>(ibuf), SIZE * char_size)) <
            0) {
            auto _error = SSL_get_error(this->__sslstream, _read);
            _want_read = (_error == SSL_ERROR_WANT_READ);
            if (!_want_read) { this->report_ssl_error(); }
            break;
        }

        if (_read > 0) { _actually_read += _read; }
    } while (_want_read);

    if (_actually_read == 0) { return __traits_type::eof(); }
    __buf_type::setg(ibuf, ibuf, ibuf + _actually_read);
    return __traits_type::to_int_type(*__buf_type::gptr());
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::report_error() -> void {
    this->__error_code = errno;
    this->__error_string = std::string(std::strerror(errno));
    throw_with_line_nr(zpt::ClosedException, this->__error_string);
}

template<typename Char>
auto zpt::basic_socketbuf<Char>::report_ssl_error() -> void {
    this->__sslstream = nullptr;
    this->__context = nullptr;
    this->__error_code = ERR_get_error();
    this->__error_string = zpt::ssl_error_print(this->__error_code);
    zlog(this->__error_string, zpt::error);
    throw_with_line_nr(zpt::ClosedException, this->__error_string);
}

template<typename Char>
zpt::basic_socketstream<Char>::basic_socketstream()
  : __stream_type(&__buf)
  , __is_error(false) {}

template<typename Char>
zpt::basic_socketstream<Char>::basic_socketstream(int s,
                                                  zpt::sockaddrin_t const& _address,
                                                  bool _ssl,
                                                  short _protocol)
  : __stream_type(&__buf)
  , __is_error(false) {
    this->__buf.set_socket(s);
    this->__buf.set_protocol(_protocol);
    this->__buf.ssl() = _ssl;
    auto& _in_addr = reinterpret_cast<zpt::sockaddrin_t&>(__buf.address());
    _in_addr.sin_family = _address.sin_family;
    _in_addr.sin_port = _address.sin_port;
    _in_addr.sin_addr.s_addr = _address.sin_addr.s_addr;
    this->extract_ip();
    this->__is_accepted = true;
}

template<typename Char>
zpt::basic_socketstream<Char>::basic_socketstream(std::string const& _host,
                                                  std::uint16_t _port,
                                                  bool _ssl,
                                                  short _protocol,
                                                  std::string const& _ca_file,
                                                  std::string const& _ca_dir)
  : __stream_type(&__buf)
  , __is_error(false) {
    this->open(_host, _port, _ssl, _protocol, _ca_file, _ca_dir);
}

template<typename Char>
zpt::basic_socketstream<Char>::basic_socketstream(bool _ssl, short _protocol)
  : __stream_type(&__buf)
  , __is_error(false) {
    expect(_protocol == IPPROTO_UDP,
           "creating a socket with no pre-defined address and port must for UDP client");
    this->open("", 0, _ssl, _protocol);
}

template<typename Char>
zpt::basic_socketstream<Char>::basic_socketstream(int s, zpt::sockaddrun_t const& _address)
  : __stream_type(&__buf)
  , __is_error(false) {
    this->__buf.set_socket(s);
    this->__buf.set_protocol(UNIXPROTO_RAW);
    this->__buf.ssl() = false;
    auto& _in_addr = reinterpret_cast<zpt::sockaddrun_t&>(__buf.address());
    bzero((char*)&_in_addr, sizeof _in_addr);
    _in_addr.sun_family = AF_UNIX;
    strncpy(_in_addr.sun_path, _address.sun_path, sizeof _in_addr.sun_path);
}

template<typename Char>
zpt::basic_socketstream<Char>::basic_socketstream(std::string const& _path)
  : __stream_type(&__buf)
  , __is_error(false) {
    this->open(_path);
}

template<typename Char>
zpt::basic_socketstream<Char>::~basic_socketstream() {
    try {
        this->flush();
    }
    catch (...) {
    }
    this->close();
}

template<typename Char>
zpt::basic_socketstream<Char>::operator int() {
    return this->__buf.get_socket();
}

template<typename Char>
zpt::basic_socketstream<Char>::operator std::string() {
    std::ostringstream _oss;
    switch (this->__buf.protocol()) {
        case IPPROTO_TCP: {
            _oss << "tcp" << (this->__buf.ssl() ? "+ssl" : "") << "://"
                 << (this->__is_accepted ? std::format("{}@", this->__buf.get_socket()) : "")
                 << this->host() << ":" << this->port();
            break;
        }
        case IPPROTO_UDP: {
            _oss << "udp" << (this->__buf.ssl() ? "+ssl" : "") << "://" << this->host() << ":"
                 << this->port();
            break;
        }
        case UNIXPROTO_RAW: {
            _oss << "unix:"
                 << (this->__is_accepted ? std::format("{}@", this->__buf.get_socket()) : "")
                 << this->host();
            break;
        }
        default: {
            _oss << "raw";
        }
    }
    _oss << std::flush;
    return _oss.str();
}

template<typename Char>
auto zpt::basic_socketstream<Char>::set_peer(std::string const& _address, int _port) -> void {
    auto& _peer = reinterpret_cast<zpt::sockaddrin_t&>(this->__buf.peer());

    ::hostent* _he = gethostbyname(_address.c_str());
    expect(_he != nullptr, "couldn't translate the provided address");

    std::string _addr{ reinterpret_cast<char*>(_he->h_addr), static_cast<size_t>(_he->h_length) };
    std::copy(_addr.c_str(),
              _addr.c_str() + _addr.length(),
              reinterpret_cast<char*>(&_peer.sin_addr.s_addr));
    _peer.sin_family = AF_INET;
    _peer.sin_port = htons(_port);
}

template<typename Char>
auto zpt::basic_socketstream<Char>::ssl() -> bool& {
    return this->__buf.ssl();
}

template<typename Char>
auto zpt::basic_socketstream<Char>::get_ssl() -> SSL* {
    return this->__buf.get_ssl();
}

template<typename Char>
auto zpt::basic_socketstream<Char>::host() -> std::string& {
    return this->__buf.host();
}

template<typename Char>
auto zpt::basic_socketstream<Char>::port() -> int& {
    return this->__buf.port();
}

template<typename Char>
auto zpt::basic_socketstream<Char>::protocol() -> short {
    return this->__buf.protocol();
}

template<typename Char>
auto zpt::basic_socketstream<Char>::assign(int _sockfd) -> void {
    this->__buf.set_socket(_sockfd);
    this->__buf.ssl() = false;
}

template<typename Char>
auto zpt::basic_socketstream<Char>::assign(int _sockfd, SSL_CTX* _ctx) -> void {
    this->__buf.set_socket(_sockfd);
    this->__buf.set_context(_ctx, this->__is_accepted);
    this->__buf.ssl() = true;
}

template<typename Char>
auto zpt::basic_socketstream<Char>::close() -> void {
    if (this->__buf.get_socket() != INVALID_FD) {
        ::shutdown(this->__buf.get_socket(), SHUT_RDWR);
        ::close(this->__buf.get_socket());
    }
    this->__buf.set_socket(INVALID_FD);
}

template<typename Char>
auto zpt::basic_socketstream<Char>::is_open() -> bool {
    return (!__is_error && this->__buf.get_socket() != INVALID_FD && this->__buf.__good());
}

template<typename Char>
auto zpt::basic_socketstream<Char>::ready() -> bool {
    pollfd _p{ this->__buf.get_socket(), POLLIN, 0 };
    return ::poll(&_p, 1, -1) == 1 && (_p.revents & POLLIN);
}

template<typename Char>
auto zpt::basic_socketstream<Char>::is_error() -> bool {
    return this->__buf.error_code() != 0;
}

template<typename Char>
auto zpt::basic_socketstream<Char>::error_code() -> unsigned int& {
    return this->__buf.error_code();
}

template<typename Char>
auto zpt::basic_socketstream<Char>::error_string() -> std::string& {
    return this->__buf.error_string();
}

template<typename Char>
auto zpt::basic_socketstream<Char>::open(std::string const& _host,
                                         std::uint16_t _port,
                                         bool _ssl,
                                         short _protocol,
                                         std::string const& _ca_file,
                                         std::string const& _ca_dir) -> bool {
    if (this->is_open()) { this->close(); }
    this->__buf.host() = _host;
    this->__buf.port() = _port;
    this->__buf.ca_file() = _ca_file;
    this->__buf.ca_dir() = _ca_dir;
    this->__buf.set_protocol(_protocol);
    this->__buf.ssl() = _ssl;

    auto& _in_address = reinterpret_cast<zpt::sockaddrin_t&>(this->__buf.address());
    _in_address.sin_family = AF_INET;
    _in_address.sin_addr.s_addr = htonl(INADDR_ANY);
    _in_address.sin_port = htons(_port);

    if (!_ssl) {
        switch (_protocol) {
            case IPPROTO_TCP: {
                return this->open_ip();
            }
            case IPPROTO_UDP: {
                return this->open_udp();
            }
            default: {
                break;
            }
        }
        return false;
    }
    else { return this->open_ssl(); }
}

template<typename Char>
auto zpt::basic_socketstream<Char>::open(std::string const& _path) -> bool {
    if (this->is_open()) { this->close(); }
    this->__buf.host() = _path;
    this->__buf.set_protocol(UNIXPROTO_RAW);
    this->__buf.ssl() = false;

    auto& _in_address = reinterpret_cast<zpt::sockaddrun_t&>(this->__buf.address());
    bzero((char*)&_in_address, sizeof _in_address);
    _in_address.sun_family = AF_UNIX;
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstringop-truncation"
    strncpy(_in_address.sun_path, _path.data(), sizeof _in_address.sun_path);
#pragma GCC diagnostic pop

    auto _sd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (::connect(_sd, &this->__buf.address(), sizeof this->__buf.address()) < 0) {
        this->report_error();
    }
    else { this->__buf.set_socket(_sd); }
    return true;
}

template<typename Char>
auto zpt::basic_socketstream<Char>::open_ip() -> bool {
    auto& _in_address = reinterpret_cast<zpt::sockaddrin_t&>(this->__buf.address());
    zpt::bind_to_address(_in_address, this->__buf.host());

    auto _sd = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (::connect(_sd, &this->__buf.address(), sizeof this->__buf.address()) < 0) {
        this->report_error();
        return false;
    }
    this->__buf.set_socket(_sd);
    return true;
}

template<typename Char>
auto zpt::basic_socketstream<Char>::open_udp() -> bool {
    auto _sd = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    int _reuse = 1;
    setsockopt(_sd, SOL_SOCKET, SO_REUSEADDR, &_reuse, sizeof _reuse);
    int _broadcast_enable = 1;
    setsockopt(_sd, SOL_SOCKET, SO_BROADCAST, &_broadcast_enable, sizeof(_broadcast_enable));
    int _buffer_len = 1024 * 512;
    setsockopt(_sd, SOL_SOCKET, SO_RCVBUF, &_buffer_len, sizeof(_buffer_len));

    if (this->__buf.host() != zpt::ADDR_ANONYMOUS) {
        auto& _in_address = reinterpret_cast<zpt::sockaddrin_t&>(this->__buf.address());
        auto _is_multicast = zpt::is_multicast_address(this->__buf.host());

        if (::bind(_sd, reinterpret_cast<zpt::sockaddr_t*>(&_in_address), sizeof(_in_address)) <
            0) {
            this->report_error();
        }

        if (_is_multicast) {
            struct ip_mreq _mreq;
            _mreq.imr_multiaddr.s_addr = inet_addr(this->__buf.host().data());
            _mreq.imr_interface.s_addr = _in_address.sin_addr.s_addr;

            if (setsockopt(_sd, IPPROTO_IP, IP_ADD_MEMBERSHIP, (char*)&_mreq, sizeof(_mreq)) < 0) {
                this->report_error();
            }
        }
    }

    this->__buf.set_socket(_sd);
    return true;
}

template<typename Char>
auto zpt::basic_socketstream<Char>::open_ssl() -> bool {
    auto& _in_address = reinterpret_cast<zpt::sockaddrin_t&>(this->__buf.address());
    zpt::bind_to_address(_in_address, this->__buf.host());

    auto _sd = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (::connect(_sd,
                  reinterpret_cast<sockaddr*>(&this->__buf.address()),
                  sizeof this->__buf.address()) < 0) {
        this->report_error();
    }
    else {
        SSL_library_init();
        OpenSSL_add_all_algorithms();
        SSL_load_error_strings();
        SSL_CTX* _context = SSL_CTX_new(SSLv23_method());
        if (_context == nullptr) { this->report_ssl_error(); }
        else {
            SSL_CTX_set_verify(_context, SSL_VERIFY_PEER, nullptr);
            if (!this->__buf.ca_file().empty() || !this->__buf.ca_dir().empty()) {
                expect(SSL_CTX_load_verify_locations(
                         _context,
                         this->__buf.ca_file().empty() ? nullptr : this->__buf.ca_file().data(),
                         this->__buf.ca_dir().empty() ? nullptr : this->__buf.ca_dir().data()) == 1,
                       "unable to load the TLS trust anchors '" << this->__buf.ca_file() << "' / '"
                                                                << this->__buf.ca_dir()
                                                                << "': " << zpt::ssl_error_print());
            }
            else {
                expect(SSL_CTX_set_default_verify_paths(_context) == 1,
                       "no TLS trust anchors configured and the system trust store is "
                       "unavailable: "
                         << zpt::ssl_error_print());
            }
            SSL_CTX_set_security_level(_context, 2);
            SSL_CTX_set_min_proto_version(_context, TLS1_2_VERSION);
#if ZPT_OPENSSL_HAS_PQC
            expect(SSL_CTX_set1_groups_list(_context, "X25519MLKEM768:X25519:prime256v1") == 1,
                   "unable to set the TLS key-exchange groups: " << zpt::ssl_error_print());
#endif
            this->assign(_sd, _context);
            SSL_set_tlsext_host_name(this->__buf.get_ssl(), this->__buf.host().data());
            auto _connected = SSL_connect(this->__buf.get_ssl());
            expect(
              _connected > 0,
              "error while connecting to "
                << this->__buf.host() << ":" << this->__buf.port() << ": "
                << zpt::ssl_error_print(this->__buf.get_ssl(), _connected) << " verify: "
                << X509_verify_cert_error_string(SSL_get_verify_result(this->__buf.get_ssl())));
            auto* _peer = SSL_get1_peer_certificate(this->__buf.get_ssl());
            expect(_peer != nullptr, "the TLS peer presented no certificate");
            zpt::sentry _peer_guard{ [_peer]() { X509_free(_peer); } };
            expect(zpt::crypto::is_strong_key(X509_get0_pubkey(_peer)),
                   "the TLS peer certificate key must be RSA-" << zpt::crypto::rsa_key_bits
                                                               << " or larger, or EC P-256 or "
                                                                  "larger");
#if ZPT_OPENSSL_HAS_PQC
            zlog("TLS key-exchange group with "
                   << this->__buf.host() << ":" << this->__buf.port() << ": "
                   << SSL_group_to_name(this->__buf.get_ssl(),
                                        SSL_get_negotiated_group(this->__buf.get_ssl())),
                 zpt::trace);
#endif

            struct timeval _rto_on{ .tv_sec = 0, .tv_usec = 500 };
            ::setsockopt(
              this->__buf.get_socket(), SOL_SOCKET, SO_RCVTIMEO, &_rto_on, sizeof(_rto_on));

            char _tmp[4096];
            auto _read = SSL_read(this->__buf.get_ssl(), _tmp, sizeof(_tmp));
            auto _error = SSL_get_error(this->__buf.get_ssl(), _read);
            expect(_error > 0 || _error == SSL_ERROR_WANT_READ,
                   "error while waiting for TLS ticket");

            struct timeval _rto_off{ .tv_sec = 0, .tv_usec = 0 };
            ::setsockopt(
              this->__buf.get_socket(), SOL_SOCKET, SO_RCVTIMEO, &_rto_off, sizeof(_rto_off));
        }
    }
    return true;
}

template<typename Char>
auto zpt::basic_socketstream<Char>::report_error() -> void {
    __stream_type::setstate(std::ios::failbit);
    this->__is_error = true;
    this->__buf.error_code() = errno;
    this->__buf.error_string() =
      std::format("{}: {}", std::strerror(errno), static_cast<std::string>(*this));
    throw_with_line_nr(zpt::ClosedException, this->__buf.error_string());
}

template<typename Char>
auto zpt::basic_socketstream<Char>::report_ssl_error() -> void {
    __stream_type::setstate(std::ios::failbit);
    this->__is_error = true;
    this->__buf.error_code() = ERR_get_error();
    this->__buf.error_string() = zpt::ssl_error_print(this->__buf.error_code());
    throw_with_line_nr(zpt::ClosedException, this->__buf.error_string());
}

template<typename Char>
auto zpt::basic_socketstream<Char>::extract_ip() -> void {
    struct sockaddr_in _my_addr;
    bzero(&_my_addr, sizeof(_my_addr));
    socklen_t _len = sizeof(_my_addr);
    ::getsockname(this->__buf.get_socket(), (struct sockaddr*)&_my_addr, &_len);

    char _my_ip[16];
    ::inet_ntop(AF_INET, &_my_addr.sin_addr, _my_ip, sizeof(_my_ip));
    auto _my_port = ntohs(_my_addr.sin_port);

    this->__buf.host() = _my_ip;
    this->__buf.port() = _my_port;
}

template<typename Char>
zpt::basic_serversocketstream<Char>::basic_serversocketstream()
  : __sockfd{ INVALID_FD } {}

template<typename Char>
zpt::basic_serversocketstream<Char>::basic_serversocketstream(std::string const& _transport,
                                                              std::string const& _address,
                                                              std::uint16_t _port)
  : __sockfd{ INVALID_FD }
  , __address{ _address }
  , __transport{ _transport } {
    this->bind(_address, _port);
}

template<typename Char>
zpt::basic_serversocketstream<Char>::basic_serversocketstream(std::string const& _transport,
                                                              std::string const& _path)
  : __sockfd{ INVALID_FD }
  , __transport{ _transport } {
    this->bind(_path);
}

template<typename Char>
zpt::basic_serversocketstream<Char>::~basic_serversocketstream() {
    this->close();
}

template<typename Char>
zpt::basic_serversocketstream<Char>::operator std::string() {
    std::ostringstream _oss;
    switch (this->__protocol) {
        case IPPROTO_TCP: {
            _oss << "tcp://" << this->__address << ":" << this->__port;
            break;
        }
        case UNIXPROTO_RAW: {
            _oss << "unix:" << this->__path;
            break;
        }
        default: {
            _oss << "raw";
        }
    }
    _oss << std::flush;
    return _oss.str();
}

template<typename Char>
auto zpt::basic_serversocketstream<Char>::close() -> void {
    ::shutdown(this->__sockfd, SHUT_RDWR);
    ::close(this->__sockfd);
    this->__sockfd = INVALID_FD;
}

template<typename Char>
auto zpt::basic_serversocketstream<Char>::is_open() -> bool {
    return this->__sockfd != INVALID_FD;
}

template<typename Char>
auto zpt::basic_serversocketstream<Char>::ready() -> bool {
    fd_set sockset;
    FD_ZERO(&sockset);
    FD_SET(this->__sockfd, &sockset);
    return select(this->__sockfd + 1, &sockset, nullptr, nullptr, nullptr) == 1;
}

template<typename Char>
auto zpt::basic_serversocketstream<Char>::bind(std::string const& _address, std::uint16_t _port)
  -> bool {
    this->__port = _port;
    this->__protocol = IPPROTO_TCP;
    this->__sockfd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (this->__sockfd <= INVALID_FD) { return false; }

    auto _opt = 1;
    if (setsockopt(this->__sockfd, SOL_SOCKET, SO_REUSEADDR, (char*)&_opt, sizeof _opt) ==
        SO_ERROR) {
        ::shutdown(this->__sockfd, SHUT_RDWR);
        ::close(this->__sockfd);
        this->__sockfd = INVALID_FD;
        throw_with_line_nr(zpt::ClosedException, std::strerror(errno));
    }

    struct sockaddr_in _serv_addr;
    bzero((char*)&_serv_addr, sizeof _serv_addr);
    _serv_addr.sin_family = AF_INET;
    _serv_addr.sin_port = htons(_port);
    if (!zpt::bind_to_address(_serv_addr, _address)) {
        ::shutdown(this->__sockfd, SHUT_RDWR);
        ::close(this->__sockfd);
        this->__sockfd = INVALID_FD;
        return false;
    }

    if (::bind(this->__sockfd, reinterpret_cast<zpt::sockaddr_t*>(&_serv_addr), sizeof _serv_addr) <
        0) {
        ::shutdown(this->__sockfd, SHUT_RDWR);
        ::close(this->__sockfd);
        this->__sockfd = INVALID_FD;
        throw_with_line_nr(zpt::ClosedException, std::strerror(errno));
    }
    ::listen(this->__sockfd, 100);
    return true;
}

template<typename Char>
auto zpt::basic_serversocketstream<Char>::bind(std::string const& _path) -> bool {
    this->__path = _path;
    this->__protocol = UNIXPROTO_RAW;
    this->__sockfd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (this->__sockfd <= INVALID_FD) { return false; }

    struct sockaddr_un _serv_addr;
    bzero((char*)&_serv_addr, sizeof _serv_addr);
    _serv_addr.sun_family = AF_UNIX;
    strncpy(_serv_addr.sun_path, _path.data(), (sizeof _serv_addr.sun_path) - 1);
    if (::bind(this->__sockfd, reinterpret_cast<zpt::sockaddr_t*>(&_serv_addr), sizeof _serv_addr) <
        0) {
        ::shutdown(this->__sockfd, SHUT_RDWR);
        ::close(this->__sockfd);
        this->__sockfd = INVALID_FD;
        throw_with_line_nr(zpt::ClosedException, std::strerror(errno));
    }
    ::listen(this->__sockfd, 100);
    return true;
}

template<typename Char>
auto zpt::basic_serversocketstream<Char>::accept() -> zpt::stream {
    expect(this->__sockfd != INVALID_FD, "server socket file descriptor is invalid");
    switch (this->__protocol) {
        case IPPROTO_TCP: {
            zpt::sockaddrin_t _cli_addr{};
            socklen_t _clilen = sizeof(zpt::sockaddrin_t);
            auto _newsockfd =
              ::accept(this->__sockfd, reinterpret_cast<zpt::sockaddr_t*>(&_cli_addr), &_clilen);

            if (this->__sockfd == INVALID_FD) {
                throw_with_line_nr(zpt::ClosedException,
                                   "server socket file descriptor has been closed");
            }

            expect(_newsockfd > 0,
                   "error while accepting new connection: " << std::string(std::strerror(errno)));

            struct linger _so_linger;
            _so_linger.l_onoff = 1;
            _so_linger.l_linger = 30;
            ::setsockopt(_newsockfd, SOL_SOCKET, SO_LINGER, &_so_linger, sizeof _so_linger);
            return zpt::make_stream<zpt::basic_socketstream<Char>>(
              this->__transport, _newsockfd, _cli_addr, zpt::NO_SSL, this->__protocol);
        }
        case UNIXPROTO_RAW: {
            zpt::sockaddrun_t _cli_addr{};
            bzero((char*)&_cli_addr, sizeof _cli_addr);
            _cli_addr.sun_family = AF_UNIX;
            strncpy(_cli_addr.sun_path, this->__path.data(), (sizeof _cli_addr.sun_path) - 1);
            auto _newsockfd = ::accept(this->__sockfd, nullptr, nullptr);

            if (this->__sockfd == INVALID_FD) {
                throw_with_line_nr(zpt::ClosedException,
                                   "server socket file descriptor has been closed");
            }

            expect(_newsockfd > 0, "error while accepting new connection");

            return zpt::make_stream<zpt::basic_socketstream<Char>>(
              this->__transport, _newsockfd, _cli_addr);
        }
    }
    return nullptr;
}

template<typename Char>
zpt::basic_ssl_serversocketstream<Char>::basic_ssl_serversocketstream(std::string const& _transport,
                                                                      std::string const& _address,
                                                                      std::uint16_t _port,
                                                                      std::string const& _cert_file,
                                                                      std::string const& _key_file)
  : zpt::basic_serversocketstream<Char>(_transport, _address, _port)
  , __context{ nullptr } {
    SSL_library_init();
    OpenSSL_add_all_algorithms();
    SSL_load_error_strings();
    this->__context = SSL_CTX_new(SSLv23_method());
    expect(this->__context != nullptr,
           "unable to create the SSL context: " << zpt::ssl_error_print());
    expect(SSL_CTX_use_certificate_file(this->__context, _cert_file.c_str(), SSL_FILETYPE_PEM) == 1,
           "unable to load the SSL certificate '" << _cert_file << "': " << zpt::ssl_error_print());
    expect(SSL_CTX_use_PrivateKey_file(this->__context, _key_file.c_str(), SSL_FILETYPE_PEM) == 1,
           "unable to load the SSL private key '" << _key_file << "': " << zpt::ssl_error_print());
    expect(SSL_CTX_check_private_key(this->__context) == 1,
           "the SSL private key '" << _key_file << "' does not match the certificate");
    auto* _pkey = SSL_CTX_get0_privatekey(this->__context);
    expect(zpt::crypto::is_strong_key(_pkey),
           "the SSL private key '" << _key_file << "' must be an RSA-" << zpt::crypto::rsa_key_bits
                                   << " or larger, or EC P-256 or larger key");
#if ZPT_OPENSSL_HAS_PQC
    expect(SSL_CTX_set1_groups_list(this->__context, "X25519MLKEM768:X25519:prime256v1") == 1,
           "unable to set the TLS key-exchange groups: " << zpt::ssl_error_print());
#endif
}

template<typename Char>
zpt::basic_ssl_serversocketstream<Char>::~basic_ssl_serversocketstream() {
    if (this->__context != nullptr) { SSL_CTX_free(this->__context); }
}

template<typename Char>
zpt::basic_ssl_serversocketstream<Char>::operator std::string() {
    std::ostringstream _oss;
    _oss << "tcp+ssl://" << this->__address << ":" << this->__port << std::flush;
    return _oss.str();
}

template<typename Char>
auto zpt::basic_ssl_serversocketstream<Char>::accept() -> zpt::stream {
    expect(this->__sockfd != INVALID_FD, "server socket file descriptor is invalid");

    zpt::sockaddrin_t _cli_addr{};
    socklen_t _clilen = sizeof(zpt::sockaddrin_t);
    auto _newsockfd =
      ::accept(this->__sockfd, reinterpret_cast<zpt::sockaddr_t*>(&_cli_addr), &_clilen);

    if (this->__sockfd == INVALID_FD) {
        throw_with_line_nr(zpt::ClosedException, "server socket file descriptor has been closed");
    }
    expect(_newsockfd > 0,
           "error while accepting new connection: " << std::string(std::strerror(errno)));

    struct linger _so_linger;
    _so_linger.l_onoff = 1;
    _so_linger.l_linger = 30;
    ::setsockopt(_newsockfd, SOL_SOCKET, SO_LINGER, &_so_linger, sizeof _so_linger);

    auto _stream = zpt::make_stream<zpt::basic_socketstream<Char>>(
      this->__transport, _newsockfd, _cli_addr, zpt::USE_SSL, this->__protocol);
    auto& _underlying = zpt::stream_cast<zpt::basic_socketstream<Char>>(_stream);
    _underlying.assign(_newsockfd, this->__context);

    auto _handshake = SSL_accept(_underlying.get_ssl());
    expect(_handshake > 0,
           "error while accepting new connection: " << zpt::ssl_error_print(_underlying.get_ssl(),
                                                                            _handshake));
#if ZPT_OPENSSL_HAS_PQC
    zlog("TLS key-exchange group with the accepted peer: " << SSL_group_to_name(
           _underlying.get_ssl(), SSL_get_negotiated_group(_underlying.get_ssl())),
         zpt::trace);
#endif

    return _stream;
}
