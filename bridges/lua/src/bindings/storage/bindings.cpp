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

#include <new>
#include <zapata/connector.h>
#include <zapata/lua/bindings/storage.h>

namespace {
constexpr auto _connection_metatable = "zpt.storage.connection";
constexpr auto _session_metatable = "zpt.storage.session";
constexpr auto _database_metatable = "zpt.storage.database";
constexpr auto _collection_metatable = "zpt.storage.collection";
constexpr auto _action_metatable = "zpt.storage.action";
constexpr auto _result_metatable = "zpt.storage.result";

template <typename Handle>
auto push_handle(lua_State* _state, Handle _handle, char const* _metatable) -> void {
    auto* _slot =
      static_cast<std::shared_ptr<Handle>*>(lua_newuserdata(_state, sizeof(std::shared_ptr<Handle>)));
    new (_slot) std::shared_ptr<Handle>(std::make_shared<Handle>(std::move(_handle)));
    luaL_setmetatable(_state, _metatable);
}

template <typename Handle>
auto get_handle(lua_State* _state, int _index, char const* _metatable)
  -> std::shared_ptr<Handle>& {
    auto* _slot =
      static_cast<std::shared_ptr<Handle>*>(luaL_checkudata(_state, _index, _metatable));
    return *_slot;
}

template <typename Handle>
auto release_handle(lua_State* _state) -> int {
    auto* _slot = static_cast<std::shared_ptr<Handle>*>(lua_touserdata(_state, 1));
    if (_slot != nullptr) { _slot->~shared_ptr(); }
    return 0;
}

auto to_json_arg(lua_State* _state, int _index) -> zpt::json {
    return zpt::LUA_BRIDGE().thread_instance().to_json(_state, _index);
}

auto push_json(lua_State* _state, zpt::json _value) -> void {
    zpt::LUA_BRIDGE().thread_instance().to_object(_value, _state);
}

auto register_class(lua_State* _state,
                    char const* _metatable,
                    luaL_Reg const* _methods,
                    lua_CFunction _collector) -> void {
    luaL_newmetatable(_state, _metatable);
    lua_newtable(_state);
    luaL_setfuncs(_state, _methods, 0);
    lua_setfield(_state, -2, "__index");
    lua_pushcfunction(_state, _collector);
    lua_setfield(_state, -2, "__gc");
    lua_pop(_state, 1);
}

luaL_Reg _connection_methods[] = { { "session", zpt::lua::bindings::storage::connection_session },
                                   { "close", zpt::lua::bindings::storage::connection_close },
                                   { nullptr, nullptr } };

luaL_Reg _session_methods[] = { { "is_open", zpt::lua::bindings::storage::session_is_open },
                                { "begin", zpt::lua::bindings::storage::session_begin },
                                { "sql", zpt::lua::bindings::storage::session_sql },
                                { "commit", zpt::lua::bindings::storage::session_commit },
                                { "rollback", zpt::lua::bindings::storage::session_rollback },
                                { "database", zpt::lua::bindings::storage::session_database },
                                { nullptr, nullptr } };

luaL_Reg _database_methods[] = { { "sql", zpt::lua::bindings::storage::database_sql },
                                 { "collection", zpt::lua::bindings::storage::database_collection },
                                 { "backup", zpt::lua::bindings::storage::database_backup },
                                 { "restore", zpt::lua::bindings::storage::database_restore },
                                 { nullptr, nullptr } };

luaL_Reg _collection_methods[] = { { "add", zpt::lua::bindings::storage::collection_add },
                                   { "modify", zpt::lua::bindings::storage::collection_modify },
                                   { "remove", zpt::lua::bindings::storage::collection_remove },
                                   { "replace", zpt::lua::bindings::storage::collection_replace },
                                   { "find", zpt::lua::bindings::storage::collection_find },
                                   { "count", zpt::lua::bindings::storage::collection_count },
                                   { nullptr, nullptr } };

luaL_Reg _action_methods[] = { { "add", zpt::lua::bindings::storage::action_add },
                               { "modify", zpt::lua::bindings::storage::action_modify },
                               { "remove", zpt::lua::bindings::storage::action_remove },
                               { "replace", zpt::lua::bindings::storage::action_replace },
                               { "find", zpt::lua::bindings::storage::action_find },
                               { "set", zpt::lua::bindings::storage::action_set },
                               { "unset", zpt::lua::bindings::storage::action_unset },
                               { "patch", zpt::lua::bindings::storage::action_patch },
                               { "sort", zpt::lua::bindings::storage::action_sort },
                               { "fields", zpt::lua::bindings::storage::action_fields },
                               { "offset", zpt::lua::bindings::storage::action_offset },
                               { "limit", zpt::lua::bindings::storage::action_limit },
                               { "bind", zpt::lua::bindings::storage::action_bind },
                               { "execute", zpt::lua::bindings::storage::action_execute },
                               { nullptr, nullptr } };

luaL_Reg _result_methods[] = { { "fetch", zpt::lua::bindings::storage::result_fetch },
                               { "generated_id", zpt::lua::bindings::storage::result_generated_id },
                               { "count", zpt::lua::bindings::storage::result_count },
                               { "status", zpt::lua::bindings::storage::result_status },
                               { "message", zpt::lua::bindings::storage::result_message },
                               { "to_json", zpt::lua::bindings::storage::result_to_json },
                               { nullptr, nullptr } };

luaL_Reg _module_functions[] = { { "connect", zpt::lua::bindings::storage::connect },
                                 { nullptr, nullptr } };
} // namespace

auto zpt::lua::bindings::storage::connect(lua_State* _state) -> int {
    auto _config = ::to_json_arg(_state, 1);
    expect(_config->is_object(), "1st parameter of `zpt.storage.connect` isn't an object");
    std::string _connector;
    if (lua_gettop(_state) > 1 && lua_isstring(_state, 2) != 0) {
        _connector.assign(lua_tostring(_state, 2));
    }
    ::push_handle(_state, zpt::make_connection(_config, _connector), ::_connection_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::connection_session(lua_State* _state) -> int {
    auto& _connection =
      ::get_handle<zpt::storage::connection>(_state, 1, ::_connection_metatable);
    ::push_handle(_state, (*_connection)->session(), ::_session_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::connection_close(lua_State* _state) -> int {
    auto& _connection =
      ::get_handle<zpt::storage::connection>(_state, 1, ::_connection_metatable);
    (*_connection)->close();
    lua_pushboolean(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::session_is_open(lua_State* _state) -> int {
    auto& _session = ::get_handle<zpt::storage::session>(_state, 1, ::_session_metatable);
    lua_pushboolean(_state, (*_session)->is_open() ? 1 : 0);
    return 1;
}

auto zpt::lua::bindings::storage::session_begin(lua_State* _state) -> int {
    auto& _session = ::get_handle<zpt::storage::session>(_state, 1, ::_session_metatable);
    (*_session)->begin();
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::session_sql(lua_State* _state) -> int {
    auto& _session = ::get_handle<zpt::storage::session>(_state, 1, ::_session_metatable);
    auto _statement = std::string{ luaL_checkstring(_state, 2) };
    ::push_handle(_state, (*_session)->sql(_statement), ::_result_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::session_commit(lua_State* _state) -> int {
    auto& _session = ::get_handle<zpt::storage::session>(_state, 1, ::_session_metatable);
    (*_session)->commit();
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::session_rollback(lua_State* _state) -> int {
    auto& _session = ::get_handle<zpt::storage::session>(_state, 1, ::_session_metatable);
    (*_session)->rollback();
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::session_database(lua_State* _state) -> int {
    auto& _session = ::get_handle<zpt::storage::session>(_state, 1, ::_session_metatable);
    auto _name = std::string{ luaL_checkstring(_state, 2) };
    ::push_handle(_state, (*_session)->database(_name), ::_database_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::database_sql(lua_State* _state) -> int {
    auto& _database = ::get_handle<zpt::storage::database>(_state, 1, ::_database_metatable);
    auto _statement = std::string{ luaL_checkstring(_state, 2) };
    ::push_handle(_state, (*_database)->sql(_statement), ::_result_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::database_collection(lua_State* _state) -> int {
    auto& _database = ::get_handle<zpt::storage::database>(_state, 1, ::_database_metatable);
    auto _name = std::string{ luaL_checkstring(_state, 2) };
    ::push_handle(_state, (*_database)->collection(_name), ::_collection_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::database_backup(lua_State* _state) -> int {
    auto& _database = ::get_handle<zpt::storage::database>(_state, 1, ::_database_metatable);
    auto _path = std::filesystem::path{ luaL_checkstring(_state, 2) };
    lua_pushinteger(_state, static_cast<lua_Integer>((*_database)->backup(_path)));
    return 1;
}

auto zpt::lua::bindings::storage::database_restore(lua_State* _state) -> int {
    auto& _database = ::get_handle<zpt::storage::database>(_state, 1, ::_database_metatable);
    auto _path = std::filesystem::path{ luaL_checkstring(_state, 2) };
    lua_pushinteger(_state, static_cast<lua_Integer>((*_database)->restore(_path)));
    return 1;
}

auto zpt::lua::bindings::storage::collection_add(lua_State* _state) -> int {
    auto& _collection =
      ::get_handle<zpt::storage::collection>(_state, 1, ::_collection_metatable);
    ::push_handle(_state, (*_collection)->add(::to_json_arg(_state, 2)), ::_action_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::collection_modify(lua_State* _state) -> int {
    auto& _collection =
      ::get_handle<zpt::storage::collection>(_state, 1, ::_collection_metatable);
    ::push_handle(_state, (*_collection)->modify(::to_json_arg(_state, 2)), ::_action_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::collection_remove(lua_State* _state) -> int {
    auto& _collection =
      ::get_handle<zpt::storage::collection>(_state, 1, ::_collection_metatable);
    ::push_handle(_state, (*_collection)->remove(::to_json_arg(_state, 2)), ::_action_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::collection_replace(lua_State* _state) -> int {
    auto& _collection =
      ::get_handle<zpt::storage::collection>(_state, 1, ::_collection_metatable);
    auto _id = std::string{ luaL_checkstring(_state, 2) };
    ::push_handle(
      _state, (*_collection)->replace(_id, ::to_json_arg(_state, 3)), ::_action_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::collection_find(lua_State* _state) -> int {
    auto& _collection =
      ::get_handle<zpt::storage::collection>(_state, 1, ::_collection_metatable);
    ::push_handle(_state, (*_collection)->find(::to_json_arg(_state, 2)), ::_action_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::collection_count(lua_State* _state) -> int {
    auto& _collection =
      ::get_handle<zpt::storage::collection>(_state, 1, ::_collection_metatable);
    auto _search = lua_gettop(_state) > 1 && lua_isnil(_state, 2) == 0 ? ::to_json_arg(_state, 2)
                                                                       : json_null;
    lua_pushinteger(_state, static_cast<lua_Integer>((*_collection)->count(_search)));
    return 1;
}

auto zpt::lua::bindings::storage::action_add(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    (*_action)->add(::to_json_arg(_state, 2));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_modify(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    (*_action)->modify(::to_json_arg(_state, 2));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_remove(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    (*_action)->remove(::to_json_arg(_state, 2));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_replace(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    auto _id = std::string{ luaL_checkstring(_state, 2) };
    (*_action)->replace(_id, ::to_json_arg(_state, 3));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_find(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    (*_action)->find(::to_json_arg(_state, 2));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_set(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    auto _attribute = std::string{ luaL_checkstring(_state, 2) };
    (*_action)->set(_attribute, ::to_json_arg(_state, 3));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_unset(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    auto _attribute = std::string{ luaL_checkstring(_state, 2) };
    (*_action)->unset(_attribute);
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_patch(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    (*_action)->patch(::to_json_arg(_state, 2));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_sort(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    auto _attribute = std::string{ luaL_checkstring(_state, 2) };
    auto _ascending = lua_gettop(_state) > 2 ? lua_toboolean(_state, 3) != 0 : true;
    (*_action)->sort(_attribute, _ascending);
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_fields(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    (*_action)->fields(::to_json_arg(_state, 2));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_offset(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    (*_action)->offset(static_cast<size_t>(luaL_checkinteger(_state, 2)));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_limit(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    (*_action)->limit(static_cast<size_t>(luaL_checkinteger(_state, 2)));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_bind(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    (*_action)->bind(::to_json_arg(_state, 2));
    lua_pushvalue(_state, 1);
    return 1;
}

auto zpt::lua::bindings::storage::action_execute(lua_State* _state) -> int {
    auto& _action = ::get_handle<zpt::storage::action>(_state, 1, ::_action_metatable);
    ::push_handle(_state, (*_action)->execute(), ::_result_metatable);
    return 1;
}

auto zpt::lua::bindings::storage::result_fetch(lua_State* _state) -> int {
    auto& _result = ::get_handle<zpt::storage::result>(_state, 1, ::_result_metatable);
    auto _amount = lua_gettop(_state) > 1 ? static_cast<size_t>(luaL_checkinteger(_state, 2)) : 0;
    ::push_json(_state, (*_result)->fetch(_amount));
    return 1;
}

auto zpt::lua::bindings::storage::result_generated_id(lua_State* _state) -> int {
    auto& _result = ::get_handle<zpt::storage::result>(_state, 1, ::_result_metatable);
    ::push_json(_state, (*_result)->generated_id());
    return 1;
}

auto zpt::lua::bindings::storage::result_count(lua_State* _state) -> int {
    auto& _result = ::get_handle<zpt::storage::result>(_state, 1, ::_result_metatable);
    lua_pushinteger(_state, static_cast<lua_Integer>((*_result)->count()));
    return 1;
}

auto zpt::lua::bindings::storage::result_status(lua_State* _state) -> int {
    auto& _result = ::get_handle<zpt::storage::result>(_state, 1, ::_result_metatable);
    lua_pushinteger(_state, static_cast<lua_Integer>((*_result)->status()));
    return 1;
}

auto zpt::lua::bindings::storage::result_message(lua_State* _state) -> int {
    auto& _result = ::get_handle<zpt::storage::result>(_state, 1, ::_result_metatable);
    lua_pushstring(_state, (*_result)->message().data());
    return 1;
}

auto zpt::lua::bindings::storage::result_to_json(lua_State* _state) -> int {
    auto& _result = ::get_handle<zpt::storage::result>(_state, 1, ::_result_metatable);
    ::push_json(_state, (*_result)->to_json());
    return 1;
}

auto zpt::lua::bindings::storage::register_bindings(lua_State* _state) -> void {
    ::register_class(_state,
                     ::_connection_metatable,
                     ::_connection_methods,
                     &::release_handle<zpt::storage::connection>);
    ::register_class(
      _state, ::_session_metatable, ::_session_methods, &::release_handle<zpt::storage::session>);
    ::register_class(_state,
                     ::_database_metatable,
                     ::_database_methods,
                     &::release_handle<zpt::storage::database>);
    ::register_class(_state,
                     ::_collection_metatable,
                     ::_collection_methods,
                     &::release_handle<zpt::storage::collection>);
    ::register_class(
      _state, ::_action_metatable, ::_action_methods, &::release_handle<zpt::storage::action>);
    ::register_class(
      _state, ::_result_metatable, ::_result_methods, &::release_handle<zpt::storage::result>);

    lua_getglobal(_state, "zpt");
    if (lua_type(_state, -1) != LUA_TTABLE) {
        lua_pop(_state, 1);
        lua_newtable(_state);
        lua_pushvalue(_state, -1);
        lua_setglobal(_state, "zpt");
    }
    lua_newtable(_state);
    luaL_setfuncs(_state, ::_module_functions, 0);
    lua_setfield(_state, -2, "storage");
    lua_pop(_state, 1);
}
