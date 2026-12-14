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

#include <zapata/crypto/pqc.h>
#include <zapata/keystore/keystore.h>

auto zpt::keystore::make_key_pair(zpt::keystore::key_role _role) -> zpt::json {
    if (_role == zpt::keystore::key_role::kem) {
        zpt::crypto::MLKEM<> _pair{};
        return zpt::json{ "algorithm", zpt::crypto::MLKEM<>::algorithm(),
                          "public",    _pair.export_public(),
                          "private",   _pair.export_private() };
    }
    zpt::crypto::MLDSA<> _pair{};
    return zpt::json{ "algorithm", zpt::crypto::MLDSA<>::algorithm(),
                      "public",    _pair.export_public(),
                      "private",   _pair.export_private() };
}
