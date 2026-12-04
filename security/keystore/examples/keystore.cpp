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
 * @brief Demonstrates the secure key store: create, get, list, rotate, remove.
 *
 * The store persists to a SQLite file (default /tmp/zapata-keystore/keystore) and
 * keeps every secret encrypted. Run it to see the round-trip in action.
 */

#include <iostream>
#include <zapata/config/config.h>
#include <zapata/crypto/pqc.h>
#include <zapata/keystore.h>

int main() {
    zpt::GLOBAL_CONFIG()["keystore"]["path"] = "/tmp/keystore";
    // Root of trust. In production, source this from the environment
    // (ZAPATA_KEYSTORE_PASSPHRASE) or configuration -- never from source.
    auto& _store = zpt::KEY_STORE("demo-passphrase-change-me");

    // Create secrets (optionally with metadata).
    _store.create(
      "api/github", "ghp_secret_token_123", zpt::json{ "scope", "repo", "owner", "zapata" });
    _store.create("db/main", "hunter2");
    std::cout << "created 2 keys\n";

    // Retrieve.
    std::cout << "github token = " << _store.get("api/github") << "\n";

    // List (metadata is shown, secret values never are).
    std::cout << "keys = " << _store.list().stringify() << "\n";

    // Rotate (replaces the value, bumps the version).
    _store.rotate("api/github", "ghp_rotated_token_456");
    std::cout << "rotated github token = " << _store.get("api/github") << "\n";

    // Presence + removal.
    std::cout << "has(db/main) = " << std::boolalpha << _store.has("db/main") << "\n";
    _store.remove("db/main");
    std::cout << "has(db/main) after remove = " << _store.has("db/main") << "\n";

    // Post-quantum key lifecycle: generate, store the private half, use, rotate.
    auto _kem_pair = zpt::keystore::make_key_pair(zpt::keystore::key_role::kem);
    std::cout << "generated " << _kem_pair("algorithm") << " key pair\n";
    _store.create("pq/kem", _kem_pair("private")->string(), zpt::json{ "role", "kem" });

    auto _peer_kem = zpt::crypto::MLKEM<>::from_public(_kem_pair("public")->string());
    auto [_ciphertext, _secret] = _peer_kem.encapsulate();
    auto _owner_kem = zpt::crypto::MLKEM<>::from_private(_store.get("pq/kem")("secret")->string());
    std::cout << "decapsulated shared secret matches = " << std::boolalpha
              << (_owner_kem.decapsulate(_ciphertext) == _secret) << "\n";

    auto _dsa_pair = zpt::keystore::make_key_pair(zpt::keystore::key_role::signature);
    auto _signer = zpt::crypto::MLDSA<>::from_private(_dsa_pair("private")->string());
    auto _verifier = zpt::crypto::MLDSA<>::from_public(_dsa_pair("public")->string());
    auto _signature = _signer.sign("release artifact");
    std::cout << "signature verifies = " << _verifier.verify("release artifact", _signature)
              << "\n";

    auto _rotated = zpt::keystore::make_key_pair(zpt::keystore::key_role::kem);
    _store.rotate("pq/kem", _rotated("private")->string());
    std::cout << "rotated pq/kem to a fresh " << _rotated("algorithm") << " pair\n";

    return 0;
}
