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
#include <zapata/lua/bindings/storage.h>
#include <zapata/startup.h>

/**
 * @brief Plugin load callback: registers the `zpt.storage` Lua module.
 * @param _plugin The plugin instance providing configuration.
 *
 * Requires the base bindings plugin (`builtin:lua-bindings-base` or equivalent)
 * to have loaded first, since it extends the `zpt` global table. Which storage
 * engines `zpt.storage.connect` can reach depends on the storage plugins
 * loaded at runtime.
 */
extern "C" auto _zpt_load_(zpt::plugin& _plugin [[maybe_unused]]) -> void {
    zpt::LUA_BRIDGE().add_module(zpt::lua::bindings::storage::register_bindings,
                                 { "module", "zpt.storage" });
    zlog("Initialized LUA storage bindings", zpt::info);
}

/**
 * @brief Plugin unload callback for the `zpt.storage` Lua module.
 * @param _plugin The plugin instance being unloaded.
 */
extern "C" auto _zpt_unload_(zpt::plugin& _plugin [[maybe_unused]]) -> void {
    zlog("Unloaded LUA storage bindings", zpt::info);
}
