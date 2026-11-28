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

#include <iostream>
#include <zapata/lua.h>
#include <zapata/startup.h>

/**
 * @brief Plugin load callback: registers the core `zpt` Lua module bindings.
 * @param _plugin The plugin instance providing configuration.
 *
 * Must be loaded before any `zapata-bridge-lua-bindings-*-plugin`, since the
 * module bindings extend the `zpt` global table created here.
 */
extern "C" auto _zpt_load_(zpt::plugin& _plugin [[maybe_unused]]) -> void {
    zpt::LUA_BRIDGE().add_module(zpt::lua::register_bindings, { "module", "zpt" });
    zlog("Initialized LUA base bindings", zpt::info);
}

/**
 * @brief Plugin unload callback for the core `zpt` Lua module bindings.
 * @param _plugin The plugin instance being unloaded.
 */
extern "C" auto _zpt_unload_(zpt::plugin& _plugin [[maybe_unused]]) -> void {
    zlog("Unloaded LUA base bindings", zpt::info);
}
