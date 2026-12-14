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
 * @file pqc.cpp
 * @brief Standalone round-trip checks for the post-quantum primitives.
 *
 * Verifies ML-KEM encapsulation/decapsulation (including a tampered ciphertext
 * and serialisation round trips) and ML-DSA sign/verify (including rejection
 * of a tampered message and a serialisation round trip), then repeats both
 * round trips on the highest templated security level.
 */

#include <iostream>
#include <zapata/crypto/pqc.h>

/**
 * @brief Reports one check outcome and counts failures.
 * @param _ok Whether the checked condition held.
 * @param _label Human-readable check label.
 * @param _failures Failure counter incremented when the condition didn't hold.
 * @return void
 */
auto check(bool _ok, std::string const& _label, size_t& _failures) -> void {
    if (_ok) { std::cout << "ok: " << _label << std::endl; }
    else {
        ++_failures;
        std::cout << "FAIL: " << _label << std::endl;
    }
}

auto main() -> int {
    size_t _failures{ 0 };
    std::cout << "kem algorithm = " << zpt::crypto::MLKEM<>::algorithm()
              << ", dsa algorithm = " << zpt::crypto::MLDSA<>::algorithm() << std::endl;

    zpt::crypto::MLKEM<> _kem;
    auto [_ciphertext, _secret] = _kem.encapsulate();
    ::check(_kem.decapsulate(_ciphertext) == _secret,
            "ML-KEM encapsulate/decapsulate round trip",
            _failures);

    auto _tampered = _ciphertext;
    _tampered[0] ^= 0xff;
    auto _tamper_rejected = false;
    try {
        _tamper_rejected = _kem.decapsulate(_tampered) != _secret;
    }
    catch (std::exception const&) {
        _tamper_rejected = true;
    }
    ::check(_tamper_rejected, "ML-KEM rejects a tampered ciphertext", _failures);

    auto _peer = zpt::crypto::MLKEM<>::from_public(_kem.export_public());
    auto [_peer_ct, _peer_ss] = _peer.encapsulate();
    ::check(_kem.decapsulate(_peer_ct) == _peer_ss,
            "ML-KEM round trip through an exported public key",
            _failures);
    auto _restored = zpt::crypto::MLKEM<>::from_private(_kem.export_private());
    ::check(_restored.decapsulate(_ciphertext) == _secret,
            "ML-KEM round trip through an exported private key",
            _failures);

    zpt::crypto::MLDSA<> _dsa;
    auto _signature = _dsa.sign("signed message");
    ::check(_dsa.verify("signed message", _signature), "ML-DSA sign/verify round trip", _failures);
    ::check(!_dsa.verify("tampered message", _signature),
            "ML-DSA verify rejects a tampered message",
            _failures);
    auto _verifier = zpt::crypto::MLDSA<>::from_public(_dsa.export_public());
    ::check(_verifier.verify("signed message", _signature),
            "ML-DSA verify through an exported public key",
            _failures);

    zpt::crypto::MLKEM<5> _kem5;
    auto [_ct5, _ss5] = _kem5.encapsulate();
    ::check(
      _kem5.decapsulate(_ct5) == _ss5, "templated ML-KEM honours its level parameter", _failures);
    zpt::crypto::MLDSA<5> _dsa5;
    auto _signature5 = _dsa5.sign("level 5 message");
    ::check(_dsa5.verify("level 5 message", _signature5),
            "templated ML-DSA honours its level parameter",
            _failures);

    std::cout << "PQC example failures: " << _failures << std::endl;
    return _failures == 0 ? 0 : 1;
}
