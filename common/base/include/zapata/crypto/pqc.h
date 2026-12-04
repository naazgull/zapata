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
 * @file pqc.h
 * @brief Post-quantum primitives: ML-KEM key encapsulation and ML-DSA signatures.
 *
 * Provides key pair generation, encapsulation and decapsulation (ML-KEM, FIPS
 * 203) and sign/verify (ML-DSA, FIPS 204) on top of the OpenSSL EVP interface,
 * with the NIST security level as a template parameter. OpenSSL builds below
 * 3.5 lack the FIPS 203 and 204 algorithms; there the same interface is served
 * by RSA-2048 (OAEP for encapsulation, PSS for signatures), so callers keep
 * full functionality with classical security.
 */

#pragma once

#include <memory>
#include <openssl/evp.h>
#include <openssl/opensslv.h>
#include <openssl/rand.h>
#include <string>
#include <utility>
#include <vector>
#include <zapata/base/expect.h>
#include <zapata/crypto/rsa.h>

#if !defined(OPENSSL_VERSION_MAJOR) || OPENSSL_VERSION_MAJOR < 3 || OPENSSL_VERSION_MAJOR > 4
#error "zpt::crypto PQC primitives support OpenSSL versions 3 and 4 only"
#endif

#if !defined(ZPT_OPENSSL_HAS_PQC)
#if OPENSSL_VERSION_MAJOR > 3 || (OPENSSL_VERSION_MAJOR == 3 && OPENSSL_VERSION_MINOR >= 5)
#define ZPT_OPENSSL_HAS_PQC 1
#else
#define ZPT_OPENSSL_HAS_PQC 0
#endif
#endif

namespace zpt::crypto {

/** @brief OpenSSL algorithm name of the ML-KEM parameter set for a NIST level. */
inline constexpr auto ml_kem_name(int _level) -> char const* {
    return _level == 1 ? "ML-KEM-512" : (_level == 3 ? "ML-KEM-768" : "ML-KEM-1024");
}

/** @brief OpenSSL algorithm name of the ML-DSA parameter set for a NIST level. */
inline constexpr auto ml_dsa_name(int _level) -> char const* {
    return _level == 1 ? "ML-DSA-44" : (_level == 3 ? "ML-DSA-65" : "ML-DSA-87");
}

#if ZPT_OPENSSL_HAS_PQC

/**
 * @brief ML-KEM key pair with encapsulation and decapsulation.
 *
 * Owns an OpenSSL `EVP_PKEY` of the @ref Level parameter set. Encapsulation
 * uses the public half and produces a ciphertext plus a fresh shared secret;
 * decapsulation recovers that secret with the private half.
 *
 * @tparam Level NIST security level (1, 3 or 5), enforced by a `static_assert`
 *         at instantiation.
 *
 * @par Example
 * @code
 * zpt::crypto::MLKEM<> owner;                 // ML-KEM-768
 * auto peer = zpt::crypto::MLKEM<>::from_public(owner.export_public());
 * auto [ciphertext, secret] = peer.encapsulate();
 * auto recovered = owner.decapsulate(ciphertext);
 * @endcode
 */
template<int Level = 3>
class MLKEM {
  public:
    static_assert(Level == 1 || Level == 3 || Level == 5,
                  "zpt::crypto::MLKEM requires NIST security level 1, 3 or 5");

    /**
     * @brief Generates a fresh ML-KEM key pair.
     * @throws std::runtime_error If the key context or the key generation fails.
     */
    MLKEM();
    MLKEM(MLKEM const& _rhs) = delete;
    MLKEM(MLKEM&& _rhs) = default;
    ~MLKEM() = default;

    auto operator=(MLKEM const& _rhs) -> MLKEM& = delete;
    auto operator=(MLKEM&& _rhs) -> MLKEM& = default;

    /** @brief Encapsulates a fresh shared secret to the public half.
     * @return The ciphertext and the shared secret.
     * @throws std::runtime_error If the encapsulation context or operation fails. */
    auto encapsulate() -> std::pair<std::vector<unsigned char>, std::vector<unsigned char>>;
    /** @brief Recovers the shared secret of a ciphertext with the private half.
     * @param _ciphertext The encapsulation ciphertext bytes.
     * @return The shared secret.
     * @throws std::runtime_error If the decapsulation context or operation fails. */
    auto decapsulate(std::vector<unsigned char> const& _ciphertext) -> std::vector<unsigned char>;
    /** @brief Serialises the private half as base64 PKCS#8 DER. */
    auto export_private() const -> std::string;
    /** @brief Serialises the public half as base64 SubjectPublicKeyInfo DER. */
    auto export_public() const -> std::string;
    /**
     * @brief Reconstructs a key pair from @ref export_private output.
     * @param _b64 The base64 PKCS#8 DER serialisation.
     * @throws std::runtime_error If the key is not of the @ref Level parameter set.
     */
    static auto from_private(std::string const& _b64) -> MLKEM;
    /**
     * @brief Reconstructs a public-only key from @ref export_public output.
     * @param _b64 The base64 SubjectPublicKeyInfo DER serialisation.
     * @throws std::runtime_error If the key is not of the @ref Level parameter set.
     */
    static auto from_public(std::string const& _b64) -> MLKEM;
    /** @brief Returns the OpenSSL algorithm name of the parameter set. */
    static auto algorithm() -> std::string;

  private:
    explicit MLKEM(zpt::crypto::detail::deferred_key_t) {}
    /** @brief The OpenSSL key pair, released on destruction or move. */
    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> __key{ nullptr, &EVP_PKEY_free };
};

/**
 * @brief ML-DSA key pair with signatures and verification.
 *
 * Owns an OpenSSL `EVP_PKEY` of the @ref Level parameter set. Signatures use
 * the pure ML-DSA mode (no external digest); verification needs only the
 * public half.
 *
 * @tparam Level NIST security level (1, 3 or 5), enforced by a `static_assert`
 *         at instantiation.
 *
 * @par Example
 * @code
 * zpt::crypto::MLDSA<> signer;                // ML-DSA-65
 * auto signature = signer.sign("message");
 * auto verifier = zpt::crypto::MLDSA<>::from_public(signer.export_public());
 * bool valid = verifier.verify("message", signature);
 * @endcode
 */
template<int Level = 3>
class MLDSA {
  public:
    static_assert(Level == 1 || Level == 3 || Level == 5,
                  "zpt::crypto::MLDSA requires NIST security level 1, 3 or 5");

    /**
     * @brief Generates a fresh ML-DSA key pair.
     * @throws std::runtime_error If the key context or the key generation fails.
     */
    MLDSA();
    MLDSA(MLDSA const& _rhs) = delete;
    MLDSA(MLDSA&& _rhs) = default;
    ~MLDSA() = default;

    auto operator=(MLDSA const& _rhs) -> MLDSA& = delete;
    auto operator=(MLDSA&& _rhs) -> MLDSA& = default;

    /** @brief Signs a message of any length with the private half.
     * @param _message The message to sign.
     * @return The signature bytes.
     * @throws std::runtime_error If the signature context or operation fails. */
    auto sign(std::string const& _message) -> std::vector<unsigned char>;
    /** @brief Verifies a signature produced by @ref sign with the public half.
     * @param _message The message the signature was computed over.
     * @param _signature The signature bytes to check.
     * @return True when the signature is valid for the message, false otherwise.
     * @throws std::runtime_error If the verification operation itself fails. */
    auto verify(std::string const& _message, std::vector<unsigned char> const& _signature) -> bool;
    /** @brief Serialises the private half as base64 PKCS#8 DER. */
    auto export_private() const -> std::string;
    /** @brief Serialises the public half as base64 SubjectPublicKeyInfo DER. */
    auto export_public() const -> std::string;
    /**
     * @brief Reconstructs a key pair from @ref export_private output.
     * @param _b64 The base64 PKCS#8 DER serialisation.
     * @throws std::runtime_error If the key is not of the @ref Level parameter set.
     */
    static auto from_private(std::string const& _b64) -> MLDSA;
    /**
     * @brief Reconstructs a public-only key from @ref export_public output.
     * @param _b64 The base64 SubjectPublicKeyInfo DER serialisation.
     * @throws std::runtime_error If the key is not of the @ref Level parameter set.
     */
    static auto from_public(std::string const& _b64) -> MLDSA;
    /** @brief Returns the OpenSSL algorithm name of the parameter set. */
    static auto algorithm() -> std::string;

  private:
    explicit MLDSA(zpt::crypto::detail::deferred_key_t) {}
    /** @brief The OpenSSL key pair, released on destruction or move. */
    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> __key{ nullptr, &EVP_PKEY_free };
};

template<int Level>
zpt::crypto::MLKEM<Level>::MLKEM() {
    std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> _ctx{
        EVP_PKEY_CTX_new_from_name(nullptr, zpt::crypto::ml_kem_name(Level), nullptr),
        &EVP_PKEY_CTX_free
    };
    expect(_ctx != nullptr, "pqc: failed to create the ML-KEM key context");
    EVP_PKEY* _raw{ nullptr };
    auto _ok = EVP_PKEY_keygen_init(_ctx.get()) == 1 && EVP_PKEY_keygen(_ctx.get(), &_raw) == 1;
    expect(_ok && _raw != nullptr, "pqc: ML-KEM key generation failed");
    this->__key.reset(_raw);
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::encapsulate()
  -> std::pair<std::vector<unsigned char>, std::vector<unsigned char>> {
    std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> _ctx{
        EVP_PKEY_CTX_new(this->__key.get(), nullptr), &EVP_PKEY_CTX_free
    };
    expect(_ctx != nullptr, "pqc: failed to create the encapsulation context");
    size_t _ct_len{ 0 };
    size_t _ss_len{ 0 };
    auto _ok = EVP_PKEY_encapsulate_init(_ctx.get(), nullptr) == 1 &&
               EVP_PKEY_encapsulate(_ctx.get(), nullptr, &_ct_len, nullptr, &_ss_len) == 1;
    expect(_ok, "pqc: ML-KEM encapsulation initialisation failed");
    std::vector<unsigned char> _ciphertext(_ct_len);
    std::vector<unsigned char> _secret(_ss_len);
    expect(
      EVP_PKEY_encapsulate(_ctx.get(), _ciphertext.data(), &_ct_len, _secret.data(), &_ss_len) == 1,
      "pqc: ML-KEM encapsulation failed");
    _ciphertext.resize(_ct_len);
    _secret.resize(_ss_len);
    return { std::move(_ciphertext), std::move(_secret) };
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::decapsulate(std::vector<unsigned char> const& _ciphertext)
  -> std::vector<unsigned char> {
    std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> _ctx{
        EVP_PKEY_CTX_new(this->__key.get(), nullptr), &EVP_PKEY_CTX_free
    };
    expect(_ctx != nullptr, "pqc: failed to create the decapsulation context");
    size_t _ss_len{ 0 };
    auto _ok = EVP_PKEY_decapsulate_init(_ctx.get(), nullptr) == 1 &&
               EVP_PKEY_decapsulate(
                 _ctx.get(), nullptr, &_ss_len, _ciphertext.data(), _ciphertext.size()) == 1;
    expect(_ok, "pqc: ML-KEM decapsulation initialisation failed (private key required)");
    std::vector<unsigned char> _secret(_ss_len);
    expect(EVP_PKEY_decapsulate(
             _ctx.get(), _secret.data(), &_ss_len, _ciphertext.data(), _ciphertext.size()) == 1,
           "pqc: ML-KEM decapsulation failed");
    _secret.resize(_ss_len);
    return _secret;
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::export_private() const -> std::string {
    return zpt::crypto::detail::pkey_export_private(this->__key.get());
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::export_public() const -> std::string {
    return zpt::crypto::detail::pkey_export_public(this->__key.get());
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::from_private(std::string const& _b64) -> zpt::crypto::MLKEM<Level> {
    zpt::crypto::MLKEM<Level> _out{ zpt::crypto::detail::deferred_key };
    _out.__key.reset(zpt::crypto::detail::pkey_import_private(_b64));
    expect(EVP_PKEY_is_a(_out.__key.get(), zpt::crypto::ml_kem_name(Level)) == 1,
           "pqc: the imported key is not a " << zpt::crypto::ml_kem_name(Level) << " key");
    return _out;
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::from_public(std::string const& _b64) -> zpt::crypto::MLKEM<Level> {
    zpt::crypto::MLKEM<Level> _out{ zpt::crypto::detail::deferred_key };
    _out.__key.reset(zpt::crypto::detail::pkey_import_public(_b64));
    expect(EVP_PKEY_is_a(_out.__key.get(), zpt::crypto::ml_kem_name(Level)) == 1,
           "pqc: the imported key is not a " << zpt::crypto::ml_kem_name(Level) << " key");
    return _out;
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::algorithm() -> std::string {
    return std::string(zpt::crypto::ml_kem_name(Level));
}

template<int Level>
zpt::crypto::MLDSA<Level>::MLDSA() {
    std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> _ctx{
        EVP_PKEY_CTX_new_from_name(nullptr, zpt::crypto::ml_dsa_name(Level), nullptr),
        &EVP_PKEY_CTX_free
    };
    expect(_ctx != nullptr, "pqc: failed to create the ML-DSA key context");
    EVP_PKEY* _raw{ nullptr };
    auto _ok = EVP_PKEY_keygen_init(_ctx.get()) == 1 && EVP_PKEY_keygen(_ctx.get(), &_raw) == 1;
    expect(_ok && _raw != nullptr, "pqc: ML-DSA key generation failed");
    this->__key.reset(_raw);
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::sign(std::string const& _message) -> std::vector<unsigned char> {
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> _ctx{ EVP_MD_CTX_new(),
                                                                  &EVP_MD_CTX_free };
    expect(_ctx != nullptr, "pqc: failed to create the signature context");
    expect(EVP_DigestSignInit(_ctx.get(), nullptr, nullptr, nullptr, this->__key.get()) == 1,
           "pqc: ML-DSA signing initialisation failed");
    auto* _in = reinterpret_cast<unsigned char const*>(_message.data());
    size_t _len{ 0 };
    expect(EVP_DigestSign(_ctx.get(), nullptr, &_len, _in, _message.size()) == 1,
           "pqc: ML-DSA signature size query failed");
    std::vector<unsigned char> _signature(_len);
    expect(EVP_DigestSign(_ctx.get(), _signature.data(), &_len, _in, _message.size()) == 1,
           "pqc: ML-DSA signing failed");
    _signature.resize(_len);
    return _signature;
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::verify(std::string const& _message,
                                       std::vector<unsigned char> const& _signature) -> bool {
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> _ctx{ EVP_MD_CTX_new(),
                                                                  &EVP_MD_CTX_free };
    expect(_ctx != nullptr, "pqc: failed to create the verification context");
    expect(EVP_DigestVerifyInit(_ctx.get(), nullptr, nullptr, nullptr, this->__key.get()) == 1,
           "pqc: ML-DSA verification initialisation failed");
    auto _result = EVP_DigestVerify(_ctx.get(),
                                    _signature.data(),
                                    _signature.size(),
                                    reinterpret_cast<unsigned char const*>(_message.data()),
                                    _message.size());
    expect(_result >= 0, "pqc: ML-DSA verification operation failed");
    return _result == 1;
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::export_private() const -> std::string {
    return zpt::crypto::detail::pkey_export_private(this->__key.get());
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::export_public() const -> std::string {
    return zpt::crypto::detail::pkey_export_public(this->__key.get());
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::from_private(std::string const& _b64) -> zpt::crypto::MLDSA<Level> {
    zpt::crypto::MLDSA<Level> _out{ zpt::crypto::detail::deferred_key };
    _out.__key.reset(zpt::crypto::detail::pkey_import_private(_b64));
    expect(EVP_PKEY_is_a(_out.__key.get(), zpt::crypto::ml_dsa_name(Level)) == 1,
           "pqc: the imported key is not an " << zpt::crypto::ml_dsa_name(Level) << " key");
    return _out;
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::from_public(std::string const& _b64) -> zpt::crypto::MLDSA<Level> {
    zpt::crypto::MLDSA<Level> _out{ zpt::crypto::detail::deferred_key };
    _out.__key.reset(zpt::crypto::detail::pkey_import_public(_b64));
    expect(EVP_PKEY_is_a(_out.__key.get(), zpt::crypto::ml_dsa_name(Level)) == 1,
           "pqc: the imported key is not an " << zpt::crypto::ml_dsa_name(Level) << " key");
    return _out;
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::algorithm() -> std::string {
    return std::string(zpt::crypto::ml_dsa_name(Level));
}

#else

/**
 * @brief ML-KEM interface served by RSA-2048 OAEP.
 *
 * OpenSSL builds below 3.5 lack the FIPS 203 algorithms; encapsulation seals a
 * fresh 256-bit secret with RSA-OAEP so the interface keeps full functionality
 * with classical security.
 *
 * @tparam Level Accepted for interface parity with the post-quantum builds.
 */
template<int Level = 3>
class MLKEM {
  public:
    static_assert(Level == 1 || Level == 3 || Level == 5,
                  "zpt::crypto::MLKEM requires NIST security level 1, 3 or 5");

    MLKEM() = default;
    MLKEM(MLKEM const& _rhs) = delete;
    MLKEM(MLKEM&& _rhs) = default;
    ~MLKEM() = default;

    auto operator=(MLKEM const& _rhs) -> MLKEM& = delete;
    auto operator=(MLKEM&& _rhs) -> MLKEM& = default;

    /** @brief Seals a fresh shared secret with the public half (RSA-OAEP).
     * @return The ciphertext and the shared secret.
     * @throws std::runtime_error If the CSPRNG or the encryption fails. */
    auto encapsulate() -> std::pair<std::vector<unsigned char>, std::vector<unsigned char>>;
    /** @brief Recovers the shared secret of a ciphertext with the private half.
     * @param _ciphertext The ciphertext bytes.
     * @return The shared secret.
     * @throws std::runtime_error If the decryption fails. */
    auto decapsulate(std::vector<unsigned char> const& _ciphertext) -> std::vector<unsigned char>;
    /** @brief Serialises the private half as base64 PKCS#8 DER. */
    auto export_private() const -> std::string;
    /** @brief Serialises the public half as base64 SubjectPublicKeyInfo DER. */
    auto export_public() const -> std::string;
    /**
     * @brief Reconstructs a key pair from @ref export_private output.
     * @param _b64 The base64 PKCS#8 DER serialisation.
     * @throws std::runtime_error If the key is not an RSA-2048 key.
     */
    static auto from_private(std::string const& _b64) -> MLKEM;
    /**
     * @brief Reconstructs a public-only key from @ref export_public output.
     * @param _b64 The base64 SubjectPublicKeyInfo DER serialisation.
     * @throws std::runtime_error If the key is not an RSA-2048 key.
     */
    static auto from_public(std::string const& _b64) -> MLKEM;
    /** @brief Returns the algorithm name backing the interface. */
    static auto algorithm() -> std::string;

  private:
    /** @brief Size in bytes of the secret sealed by the RSA fallback. */
    static constexpr std::size_t fallback_secret_size = 32;
    explicit MLKEM(zpt::crypto::detail::deferred_key_t) {}
    /** @brief The classical key pair backing the interface. */
    zpt::crypto::RSA<zpt::crypto::rsa_key_bits> __rsa{};
};

/**
 * @brief ML-DSA interface served by RSA-2048 PSS.
 *
 * OpenSSL builds below 3.5 lack the FIPS 204 algorithms; signatures use a
 * SHA-256 digest with RSA-PSS so the interface keeps full functionality with
 * classical security.
 *
 * @tparam Level Accepted for interface parity with the post-quantum builds.
 */
template<int Level = 3>
class MLDSA {
  public:
    static_assert(Level == 1 || Level == 3 || Level == 5,
                  "zpt::crypto::MLDSA requires NIST security level 1, 3 or 5");

    MLDSA() = default;
    MLDSA(MLDSA const& _rhs) = delete;
    MLDSA(MLDSA&& _rhs) = default;
    ~MLDSA() = default;

    auto operator=(MLDSA const& _rhs) -> MLDSA& = delete;
    auto operator=(MLDSA&& _rhs) -> MLDSA& = default;

    /** @brief Signs a message of any length with the private half (RSA-PSS).
     * @param _message The message to sign.
     * @return The signature bytes.
     * @throws std::runtime_error If the signing fails. */
    auto sign(std::string const& _message) -> std::vector<unsigned char>;
    /** @brief Verifies a signature produced by @ref sign with the public half.
     * @param _message The message the signature was computed over.
     * @param _signature The signature bytes to check.
     * @return True when the signature is valid for the message, false otherwise.
     * @throws std::runtime_error If the verification operation itself fails. */
    auto verify(std::string const& _message, std::vector<unsigned char> const& _signature) -> bool;
    /** @brief Serialises the private half as base64 PKCS#8 DER. */
    auto export_private() const -> std::string;
    /** @brief Serialises the public half as base64 SubjectPublicKeyInfo DER. */
    auto export_public() const -> std::string;
    /**
     * @brief Reconstructs a key pair from @ref export_private output.
     * @param _b64 The base64 PKCS#8 DER serialisation.
     * @throws std::runtime_error If the key is not an RSA-2048 key.
     */
    static auto from_private(std::string const& _b64) -> MLDSA;
    /**
     * @brief Reconstructs a public-only key from @ref export_public output.
     * @param _b64 The base64 SubjectPublicKeyInfo DER serialisation.
     * @throws std::runtime_error If the key is not an RSA-2048 key.
     */
    static auto from_public(std::string const& _b64) -> MLDSA;
    /** @brief Returns the algorithm name backing the interface. */
    static auto algorithm() -> std::string;

  private:
    explicit MLDSA(zpt::crypto::detail::deferred_key_t) {}
    /** @brief The classical key pair backing the interface. */
    zpt::crypto::RSA<zpt::crypto::rsa_key_bits> __rsa{};
};

template<int Level>
auto zpt::crypto::MLKEM<Level>::encapsulate()
  -> std::pair<std::vector<unsigned char>, std::vector<unsigned char>> {
    std::vector<unsigned char> _secret(zpt::crypto::MLKEM<Level>::fallback_secret_size);
    expect(RAND_bytes(_secret.data(), static_cast<int>(_secret.size())) == 1,
           "pqc: failed to generate the encapsulated secret");
    auto _ciphertext = this->__rsa.seal(std::string(_secret.begin(), _secret.end()));
    return { _ciphertext, _secret };
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::decapsulate(std::vector<unsigned char> const& _ciphertext)
  -> std::vector<unsigned char> {
    auto _secret = this->__rsa.open(_ciphertext);
    return { _secret.begin(), _secret.end() };
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::export_private() const -> std::string {
    return this->__rsa.export_private();
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::export_public() const -> std::string {
    return this->__rsa.export_public();
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::from_private(std::string const& _b64) -> zpt::crypto::MLKEM<Level> {
    zpt::crypto::MLKEM<Level> _out{ zpt::crypto::detail::deferred_key };
    _out.__rsa = zpt::crypto::RSA<zpt::crypto::rsa_key_bits>::from_private(_b64);
    return _out;
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::from_public(std::string const& _b64) -> zpt::crypto::MLKEM<Level> {
    zpt::crypto::MLKEM<Level> _out{ zpt::crypto::detail::deferred_key };
    _out.__rsa = zpt::crypto::RSA<zpt::crypto::rsa_key_bits>::from_public(_b64);
    return _out;
}

template<int Level>
auto zpt::crypto::MLKEM<Level>::algorithm() -> std::string {
    return "RSA-" + std::to_string(zpt::crypto::rsa_key_bits) + "-OAEP";
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::sign(std::string const& _message) -> std::vector<unsigned char> {
    return this->__rsa.sign(_message);
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::verify(std::string const& _message,
                                       std::vector<unsigned char> const& _signature) -> bool {
    return this->__rsa.verify(_message, _signature);
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::export_private() const -> std::string {
    return this->__rsa.export_private();
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::export_public() const -> std::string {
    return this->__rsa.export_public();
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::from_private(std::string const& _b64) -> zpt::crypto::MLDSA<Level> {
    zpt::crypto::MLDSA<Level> _out{ zpt::crypto::detail::deferred_key };
    _out.__rsa = zpt::crypto::RSA<zpt::crypto::rsa_key_bits>::from_private(_b64);
    return _out;
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::from_public(std::string const& _b64) -> zpt::crypto::MLDSA<Level> {
    zpt::crypto::MLDSA<Level> _out{ zpt::crypto::detail::deferred_key };
    _out.__rsa = zpt::crypto::RSA<zpt::crypto::rsa_key_bits>::from_public(_b64);
    return _out;
}

template<int Level>
auto zpt::crypto::MLDSA<Level>::algorithm() -> std::string {
    return "RSA-" + std::to_string(zpt::crypto::rsa_key_bits) + "-PSS";
}

#endif

} // namespace zpt::crypto
