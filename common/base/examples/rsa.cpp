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
 * @file rsa.cpp
 * @brief Standalone round-trip checks for the RSA-2048 primitives.
 *
 * Generates a key pair and verifies the OAEP seal/open and PSS sign/verify
 * round trips, including rejection of a tampered message, then repeats the
 * seal/open round trip on a larger templated key size (RSA-4096).
 */

#include <iostream>
#include <zapata/crypto/rsa.h>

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

    zpt::crypto::RSA<> _rsa;
    ::check(_rsa.bits() == zpt::crypto::rsa_key_bits,
            "generated key pair is RSA-2048",
            _failures);

    auto _sealed = _rsa.seal("round trip payload");
    ::check(_rsa.open(_sealed) == "round trip payload", "OAEP seal/open round trip", _failures);

    auto _signature = _rsa.sign("signed message");
    ::check(_rsa.verify("signed message", _signature), "PSS sign/verify round trip", _failures);
    ::check(!_rsa.verify("tampered message", _signature),
            "PSS verify rejects a tampered message",
            _failures);

    zpt::crypto::RSA<4096> _large;
    ::check(_large.bits() == 4096, "templated key pair honours its size parameter", _failures);
    auto _sealed_large = _large.seal("larger key payload");
    ::check(_large.open(_sealed_large) == "larger key payload",
            "OAEP seal/open round trip on RSA-4096",
            _failures);

    std::cout << "RSA example failures: " << _failures << std::endl;
    return _failures == 0 ? 0 : 1;
}
