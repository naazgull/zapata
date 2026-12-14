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

/**
 * @file rsa.h
 * @brief RSA asymmetric cryptography primitives with a compile-time key size.
 *
 * Provides key pair generation, RSA-OAEP seal/open and RSA-PSS sign/verify on
 * top of the OpenSSL 3 and 4 EVP interfaces; the supported OpenSSL range is
 * enforced at compile time, and the key size is a template parameter whose
 * invariant (at least @ref rsa_key_bits) is a `static_assert`.
 */

#pragma once

#include <memory>
#include <openssl/evp.h>
#include <openssl/opensslv.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>
#include <string>
#include <vector>
#include <zapata/base/expect.h>
#include <zapata/text/convert.h>

#if !defined(OPENSSL_VERSION_MAJOR) || OPENSSL_VERSION_MAJOR < 3 || OPENSSL_VERSION_MAJOR > 4
#error "zpt::crypto::RSA supports OpenSSL versions 3 and 4 only"
#endif

namespace zpt::crypto {

/** @brief Minimum key size in bits accepted by @ref RSA and by the TLS key policy. */
inline constexpr int rsa_key_bits = 2048;

/** @brief True when the key satisfies the TLS strength policy: RSA of at least
 *  @ref rsa_key_bits bits, or EC of at least P-256. */
inline auto is_strong_key(EVP_PKEY const* _key) -> bool {
    return _key != nullptr &&
           ((EVP_PKEY_is_a(_key, "RSA") == 1 && EVP_PKEY_get_bits(_key) >= rsa_key_bits) ||
            (EVP_PKEY_is_a(_key, "EC") == 1 && EVP_PKEY_get_bits(_key) >= 256));
}

namespace detail {

/** @brief Tag to construct a key holder without generating key material. */
struct deferred_key_t {};
/** @brief Tag value for deferred key construction. */
inline constexpr deferred_key_t deferred_key{};

/** @brief Base64 of the PKCS#8 DER encoding of a private key. */
inline auto pkey_export_private(EVP_PKEY const* _key) -> std::string {
    unsigned char* _der{ nullptr };
    auto _len = i2d_PrivateKey(_key, &_der);
    expect(_len > 0 && _der != nullptr, "crypto: failed to encode the private key as PKCS#8 DER");
    std::unique_ptr<unsigned char, void (*)(void*)> _guard{ _der,
                                                            [](void* _p) { OPENSSL_free(_p); } };
    std::vector<unsigned char> _bytes{ _der, _der + _len };
    std::string _out;
    zpt::base64::encode(_bytes, _out);
    return _out;
}

/** @brief Base64 of the SubjectPublicKeyInfo DER encoding of a public key. */
inline auto pkey_export_public(EVP_PKEY const* _key) -> std::string {
    unsigned char* _der{ nullptr };
    auto _len = i2d_PUBKEY(_key, &_der);
    expect(_len > 0 && _der != nullptr,
           "crypto: failed to encode the public key as SubjectPublicKeyInfo DER");
    std::unique_ptr<unsigned char, void (*)(void*)> _guard{ _der,
                                                            [](void* _p) { OPENSSL_free(_p); } };
    std::vector<unsigned char> _bytes{ _der, _der + _len };
    std::string _out;
    zpt::base64::encode(_bytes, _out);
    return _out;
}

/** @brief Decodes a base64 PKCS#8 private key; caller owns the result. */
inline auto pkey_import_private(std::string const& _b64) -> EVP_PKEY* {
    std::vector<unsigned char> _der;
    zpt::base64::decode(_b64, _der);
    auto const* _ptr = _der.data();
    EVP_PKEY* _key = d2i_AutoPrivateKey(nullptr, &_ptr, static_cast<long>(_der.size()));
    expect(_key != nullptr, "crypto: failed to decode the PKCS#8 private key");
    return _key;
}

/** @brief Decodes a base64 SubjectPublicKeyInfo public key; caller owns the result. */
inline auto pkey_import_public(std::string const& _b64) -> EVP_PKEY* {
    std::vector<unsigned char> _der;
    zpt::base64::decode(_b64, _der);
    auto const* _ptr = _der.data();
    EVP_PKEY* _key = d2i_PUBKEY(nullptr, &_ptr, static_cast<long>(_der.size()));
    expect(_key != nullptr, "crypto: failed to decode the SubjectPublicKeyInfo public key");
    return _key;
}

} // namespace detail

/**
 * @brief RSA key pair with OAEP encryption and PSS signatures.
 *
 * Owns an OpenSSL `EVP_PKEY` holding both halves of the pair. Encryption uses
 * RSA-OAEP with SHA-256 as digest and MGF1; signatures use a SHA-256 digest
 * with RSA-PSS and a digest-length salt.
 *
 * @tparam Bits Key size in bits; invariant: at least @ref rsa_key_bits,
 *         enforced by a `static_assert` at instantiation.
 *
 * @par Example
 * @code
 * zpt::crypto::RSA<> rsa;            // RSA-2048
 * zpt::crypto::RSA<4096> big;        // any size at or above rsa_key_bits
 * auto sealed = rsa.seal("secret");
 * auto plain = rsa.open(sealed);
 * auto signature = rsa.sign("message");
 * bool valid = rsa.verify("message", signature);
 * @endcode
 */
template<int Bits = rsa_key_bits>
class RSA {
  public:
    static_assert(Bits >= rsa_key_bits, "zpt::crypto::RSA requires a key of 2048 bits or more");

    /**
     * @brief Generates a fresh key pair of @ref Bits bits.
     * @throws std::runtime_error If the key context or the key generation fails.
     */
    RSA();
    RSA(RSA const& _rhs) = delete;
    RSA(RSA&& _rhs) = default;
    ~RSA() = default;

    auto operator=(RSA const& _rhs) -> RSA& = delete;
    auto operator=(RSA&& _rhs) -> RSA& = default;

    /** @brief Encrypts plaintext with the public key using RSA-OAEP (SHA-256).
     *
     * The plaintext must fit in a single RSA block: at most the key size minus
     * the OAEP overhead (66 bytes with SHA-256).
     * @param _plaintext The data to seal.
     * @return The ciphertext bytes.
     * @throws std::runtime_error If the cipher context or the encryption fails. */
    auto seal(std::string const& _plaintext) -> std::vector<unsigned char>;
    /** @brief Decrypts ciphertext produced by @ref seal with the private key.
     * @param _ciphertext The OAEP ciphertext bytes.
     * @return The original plaintext.
     * @throws std::runtime_error If the cipher context or the decryption fails. */
    auto open(std::vector<unsigned char> const& _ciphertext) -> std::string;
    /** @brief Signs a message of any length with the private key.
     *
     * The message is digested with SHA-256 and signed with RSA-PSS using a
     * digest-length salt.
     * @param _message The message to sign.
     * @return The signature bytes.
     * @throws std::runtime_error If the digest context or the signing fails. */
    auto sign(std::string const& _message) -> std::vector<unsigned char>;
    /** @brief Verifies a signature produced by @ref sign with the public key.
     * @param _message The message the signature was computed over.
     * @param _signature The signature bytes to check.
     * @return True when the signature is valid for the message, false otherwise.
     * @throws std::runtime_error If the verification operation itself fails. */
    auto verify(std::string const& _message, std::vector<unsigned char> const& _signature) -> bool;
    /**
     * @brief Returns the size of the underlying key in bits.
     * @return The key size in bits (@ref Bits for generated pairs).
     */
    auto bits() const -> int;
    /** @brief Serialises the private half as base64 PKCS#8 DER. */
    auto export_private() const -> std::string;
    /** @brief Serialises the public half as base64 SubjectPublicKeyInfo DER. */
    auto export_public() const -> std::string;
    /**
     * @brief Reconstructs a key pair from @ref export_private output.
     * @param _b64 The base64 PKCS#8 DER serialisation.
     * @throws std::runtime_error If the key is not an RSA key of @ref Bits bits.
     */
    static auto from_private(std::string const& _b64) -> RSA;
    /**
     * @brief Reconstructs a public-only key from @ref export_public output.
     * @param _b64 The base64 SubjectPublicKeyInfo DER serialisation.
     * @throws std::runtime_error If the key is not an RSA key of @ref Bits bits.
     */
    static auto from_public(std::string const& _b64) -> RSA;

  private:
    explicit RSA(detail::deferred_key_t) {}
    /** @brief The OpenSSL key pair, released on destruction or move. */
    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> __key{ nullptr, &EVP_PKEY_free };
};

template<int Bits>
zpt::crypto::RSA<Bits>::RSA() {
    std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> _ctx{
        EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr), &EVP_PKEY_CTX_free
    };
    if (_ctx == nullptr) {
        throw_with_line_nr(std::runtime_error, "rsa: failed to create the key context");
    }
    EVP_PKEY* _raw{ nullptr };
    auto _ok = EVP_PKEY_keygen_init(_ctx.get()) == 1 &&
               EVP_PKEY_CTX_set_rsa_keygen_bits(_ctx.get(), Bits) == 1 &&
               EVP_PKEY_keygen(_ctx.get(), &_raw) == 1;
    if (!_ok || _raw == nullptr) {
        throw_with_line_nr(std::runtime_error, "rsa: key generation failed");
    }
    this->__key.reset(_raw);
}

template<int Bits>
auto zpt::crypto::RSA<Bits>::seal(std::string const& _plaintext) -> std::vector<unsigned char> {
    std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> _ctx{
        EVP_PKEY_CTX_new(this->__key.get(), nullptr), &EVP_PKEY_CTX_free
    };
    if (_ctx == nullptr) {
        throw_with_line_nr(std::runtime_error, "rsa: failed to create the cipher context");
    }
    auto* _in = reinterpret_cast<unsigned char const*>(_plaintext.data());
    size_t _len{ 0 };
    auto _ok = EVP_PKEY_encrypt_init(_ctx.get()) == 1 &&
               EVP_PKEY_CTX_set_rsa_padding(_ctx.get(), RSA_PKCS1_OAEP_PADDING) == 1 &&
               EVP_PKEY_CTX_set_rsa_oaep_md(_ctx.get(), EVP_sha256()) == 1 &&
               EVP_PKEY_CTX_set_rsa_mgf1_md(_ctx.get(), EVP_sha256()) == 1 &&
               EVP_PKEY_encrypt(_ctx.get(), nullptr, &_len, _in, _plaintext.size()) == 1;
    if (!_ok) {
        throw_with_line_nr(std::runtime_error, "rsa: OAEP encryption initialisation failed");
    }
    std::vector<unsigned char> _ciphertext(_len);
    if (EVP_PKEY_encrypt(_ctx.get(), _ciphertext.data(), &_len, _in, _plaintext.size()) != 1) {
        throw_with_line_nr(std::runtime_error, "rsa: OAEP encryption failed");
    }
    _ciphertext.resize(_len);
    return _ciphertext;
}

template<int Bits>
auto zpt::crypto::RSA<Bits>::open(std::vector<unsigned char> const& _ciphertext) -> std::string {
    std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> _ctx{
        EVP_PKEY_CTX_new(this->__key.get(), nullptr), &EVP_PKEY_CTX_free
    };
    if (_ctx == nullptr) {
        throw_with_line_nr(std::runtime_error, "rsa: failed to create the cipher context");
    }
    size_t _len{ 0 };
    auto _ok =
      EVP_PKEY_decrypt_init(_ctx.get()) == 1 &&
      EVP_PKEY_CTX_set_rsa_padding(_ctx.get(), RSA_PKCS1_OAEP_PADDING) == 1 &&
      EVP_PKEY_CTX_set_rsa_oaep_md(_ctx.get(), EVP_sha256()) == 1 &&
      EVP_PKEY_CTX_set_rsa_mgf1_md(_ctx.get(), EVP_sha256()) == 1 &&
      EVP_PKEY_decrypt(_ctx.get(), nullptr, &_len, _ciphertext.data(), _ciphertext.size()) == 1;
    if (!_ok) {
        throw_with_line_nr(std::runtime_error, "rsa: OAEP decryption initialisation failed");
    }
    std::vector<unsigned char> _plaintext(_len);
    if (EVP_PKEY_decrypt(
          _ctx.get(), _plaintext.data(), &_len, _ciphertext.data(), _ciphertext.size()) != 1) {
        throw_with_line_nr(std::runtime_error, "rsa: OAEP decryption failed");
    }
    _plaintext.resize(_len);
    return std::string(reinterpret_cast<char const*>(_plaintext.data()), _len);
}

template<int Bits>
auto zpt::crypto::RSA<Bits>::sign(std::string const& _message) -> std::vector<unsigned char> {
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> _ctx{ EVP_MD_CTX_new(),
                                                                  &EVP_MD_CTX_free };
    if (_ctx == nullptr) {
        throw_with_line_nr(std::runtime_error, "rsa: failed to create the digest context");
    }
    EVP_PKEY_CTX* _pctx{ nullptr };
    auto _ok =
      EVP_DigestSignInit(_ctx.get(), &_pctx, EVP_sha256(), nullptr, this->__key.get()) == 1 &&
      EVP_PKEY_CTX_set_rsa_padding(_pctx, RSA_PKCS1_PSS_PADDING) == 1 &&
      EVP_PKEY_CTX_set_rsa_pss_saltlen(_pctx, RSA_PSS_SALTLEN_DIGEST) == 1;
    if (!_ok) { throw_with_line_nr(std::runtime_error, "rsa: PSS signing initialisation failed"); }
    auto* _in = reinterpret_cast<unsigned char const*>(_message.data());
    size_t _len{ 0 };
    if (EVP_DigestSign(_ctx.get(), nullptr, &_len, _in, _message.size()) != 1) {
        throw_with_line_nr(std::runtime_error, "rsa: PSS signature size query failed");
    }
    std::vector<unsigned char> _signature(_len);
    if (EVP_DigestSign(_ctx.get(), _signature.data(), &_len, _in, _message.size()) != 1) {
        throw_with_line_nr(std::runtime_error, "rsa: PSS signing failed");
    }
    _signature.resize(_len);
    return _signature;
}

template<int Bits>
auto zpt::crypto::RSA<Bits>::verify(std::string const& _message,
                                    std::vector<unsigned char> const& _signature) -> bool {
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> _ctx{ EVP_MD_CTX_new(),
                                                                  &EVP_MD_CTX_free };
    if (_ctx == nullptr) {
        throw_with_line_nr(std::runtime_error, "rsa: failed to create the digest context");
    }
    EVP_PKEY_CTX* _pctx{ nullptr };
    auto _ok =
      EVP_DigestVerifyInit(_ctx.get(), &_pctx, EVP_sha256(), nullptr, this->__key.get()) == 1 &&
      EVP_PKEY_CTX_set_rsa_padding(_pctx, RSA_PKCS1_PSS_PADDING) == 1 &&
      EVP_PKEY_CTX_set_rsa_pss_saltlen(_pctx, RSA_PSS_SALTLEN_DIGEST) == 1;
    if (!_ok) {
        throw_with_line_nr(std::runtime_error, "rsa: PSS verification initialisation failed");
    }
    auto _result = EVP_DigestVerify(_ctx.get(),
                                    _signature.data(),
                                    _signature.size(),
                                    reinterpret_cast<unsigned char const*>(_message.data()),
                                    _message.size());
    if (_result < 0) {
        throw_with_line_nr(std::runtime_error, "rsa: PSS verification operation failed");
    }
    return _result == 1;
}

template<int Bits>
auto zpt::crypto::RSA<Bits>::bits() const -> int {
    return EVP_PKEY_get_bits(this->__key.get());
}

template<int Bits>
auto zpt::crypto::RSA<Bits>::export_private() const -> std::string {
    return zpt::crypto::detail::pkey_export_private(this->__key.get());
}

template<int Bits>
auto zpt::crypto::RSA<Bits>::export_public() const -> std::string {
    return zpt::crypto::detail::pkey_export_public(this->__key.get());
}

template<int Bits>
auto zpt::crypto::RSA<Bits>::from_private(std::string const& _b64) -> zpt::crypto::RSA<Bits> {
    zpt::crypto::RSA<Bits> _rsa{ zpt::crypto::detail::deferred_key };
    _rsa.__key.reset(zpt::crypto::detail::pkey_import_private(_b64));
    expect(EVP_PKEY_is_a(_rsa.__key.get(), "RSA") == 1 &&
             EVP_PKEY_get_bits(_rsa.__key.get()) == Bits,
           "rsa: the imported key is not an RSA-" << Bits << " key");
    return _rsa;
}

template<int Bits>
auto zpt::crypto::RSA<Bits>::from_public(std::string const& _b64) -> zpt::crypto::RSA<Bits> {
    zpt::crypto::RSA<Bits> _rsa{ zpt::crypto::detail::deferred_key };
    _rsa.__key.reset(zpt::crypto::detail::pkey_import_public(_b64));
    expect(EVP_PKEY_is_a(_rsa.__key.get(), "RSA") == 1 &&
             EVP_PKEY_get_bits(_rsa.__key.get()) == Bits,
           "rsa: the imported key is not an RSA-" << Bits << " public key");
    return _rsa;
}
} // namespace zpt::crypto
