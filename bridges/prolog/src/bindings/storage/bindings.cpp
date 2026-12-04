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

#include <SWI-Prolog.h>
#include <zapata/connector.h>
#include <zapata/prolog/bindings/storage.h>

namespace {
/**
 * @brief Frees the heap-allocated shared_ptr handle stored inside a blob.
 */
template <typename Handle>
auto delete_handle(void* _value) -> int {
    delete static_cast<std::shared_ptr<Handle>*>(_value);
    return TRUE;
}

#if PLVERSION >= 110000
/**
 * @brief SWI 11 blob release callback: recovers the handle from the atom.
 */
template <typename Handle>
auto release_blob(atom_t _atom) -> int {
    return ::delete_handle<Handle>(PL_blob_data(_atom, nullptr, nullptr));
}
#else
/**
 * @brief SWI 10 blob release callback: receives the handle directly.
 */
template <typename Handle>
auto release_blob(atom_t, void* _value) -> int {
    return ::delete_handle<Handle>(_value);
}
#endif

PL_blob_t _connection_blob{
#if PLVERSION >= 110000
    .magic = PL_BLOB_MAGIC,
#endif
    .flags = PL_BLOB_NOCOPY,
    .name = "zpt_storage_connection",
    .release = &::release_blob<zpt::storage::connection> };
PL_blob_t _session_blob{
#if PLVERSION >= 110000
    .magic = PL_BLOB_MAGIC,
#endif
    .flags = PL_BLOB_NOCOPY,
    .name = "zpt_storage_session",
    .release = &::release_blob<zpt::storage::session> };
PL_blob_t _database_blob{
#if PLVERSION >= 110000
    .magic = PL_BLOB_MAGIC,
#endif
    .flags = PL_BLOB_NOCOPY,
    .name = "zpt_storage_database",
    .release = &::release_blob<zpt::storage::database> };
PL_blob_t _collection_blob{
#if PLVERSION >= 110000
    .magic = PL_BLOB_MAGIC,
#endif
    .flags = PL_BLOB_NOCOPY,
    .name = "zpt_storage_collection",
    .release = &::release_blob<zpt::storage::collection> };
PL_blob_t _action_blob{
#if PLVERSION >= 110000
    .magic = PL_BLOB_MAGIC,
#endif
    .flags = PL_BLOB_NOCOPY,
    .name = "zpt_storage_action",
    .release = &::release_blob<zpt::storage::action> };
PL_blob_t _result_blob{
#if PLVERSION >= 110000
    .magic = PL_BLOB_MAGIC,
#endif
    .flags = PL_BLOB_NOCOPY,
    .name = "zpt_storage_result",
    .release = &::release_blob<zpt::storage::result> };

template <typename Handle>
auto push_handle(term_t _term, Handle _handle, PL_blob_t* _blob) -> foreign_t {
    auto* _slot = new std::shared_ptr<Handle>{ std::make_shared<Handle>(std::move(_handle)) };
    return PL_unify_blob(_term, _slot, sizeof(*_slot), _blob);
}

template <typename Handle>
auto get_handle(term_t _term, PL_blob_t* _blob) -> std::shared_ptr<Handle>& {
    void* _value = nullptr;
    PL_blob_t* _type = nullptr;
    expect(PL_get_blob(_term, &_value, nullptr, &_type) == TRUE && _type == _blob,
           "parameter isn't the expected storage handle");
    return *static_cast<std::shared_ptr<Handle>*>(_value);
}

auto blob_type_of(term_t _term) -> PL_blob_t* {
    void* _value = nullptr;
    PL_blob_t* _type = nullptr;
    if (PL_get_blob(_term, &_value, nullptr, &_type) != TRUE) { return nullptr; }
    return _type;
}

auto json_of(term_t _term) -> zpt::json { return zpt::prolog::to_json(_term); }

auto string_of(term_t _term) -> std::string {
    auto _value = zpt::prolog::to_json(_term);
    expect(_value->is_string(), "parameter must be a string or atom");
    return _value->string();
}

auto size_of(term_t _term) -> size_t {
    auto _value = zpt::prolog::to_json(_term);
    expect(_value->is_integer(), "parameter must be an integer");
    return static_cast<size_t>(_value->integer());
}

auto unify_json(term_t _term, zpt::json _value) -> foreign_t {
    auto _out = zpt::prolog::to_object(_value);
    return PL_unify_term(_term, PL_TERM, *_out);
}

/**
 * @brief Opens a storage connection through `zpt::make_connection`.
 */
auto connect(term_t _config_pl /*+*/, term_t _connection_pl /*-*/) -> foreign_t {
    expect(PL_term_type(_config_pl) != PL_VARIABLE,
           "`zpt_storage_connect`'s first parameter must NOT be a variable");
    expect(PL_term_type(_connection_pl) == PL_VARIABLE,
           "`zpt_storage_connect`'s second parameter must be a variable");
    return ::push_handle(_connection_pl, zpt::make_connection(::json_of(_config_pl)),
                         &::_connection_blob);
}

/**
 * @brief Opens a storage connection of the named connector type.
 */
auto connect_named(term_t _config_pl /*+*/,
                   term_t _connector_pl /*+*/,
                   term_t _connection_pl /*-*/) -> foreign_t {
    expect(PL_term_type(_config_pl) != PL_VARIABLE,
           "`zpt_storage_connect`'s first parameter must NOT be a variable");
    expect(PL_term_type(_connector_pl) != PL_VARIABLE,
           "`zpt_storage_connect`'s second parameter must NOT be a variable");
    expect(PL_term_type(_connection_pl) == PL_VARIABLE,
           "`zpt_storage_connect`'s third parameter must be a variable");
    return ::push_handle(
      _connection_pl,
      zpt::make_connection(::json_of(_config_pl), ::string_of(_connector_pl)),
      &::_connection_blob);
}

auto session(term_t _connection_pl /*+*/, term_t _session_pl /*-*/) -> foreign_t {
    auto& _connection = ::get_handle<zpt::storage::connection>(_connection_pl, &::_connection_blob);
    return ::push_handle(_session_pl, (*_connection)->session(), &::_session_blob);
}

auto is_open(term_t _session_pl /*+*/) -> foreign_t {
    auto& _session = ::get_handle<zpt::storage::session>(_session_pl, &::_session_blob);
    return (*_session)->is_open() ? TRUE : FALSE;
}

auto begin(term_t _session_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    auto& _session = ::get_handle<zpt::storage::session>(_session_pl, &::_session_blob);
    (*_session)->begin();
    return PL_unify(_out_pl, _session_pl);
}

auto commit(term_t _session_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    auto& _session = ::get_handle<zpt::storage::session>(_session_pl, &::_session_blob);
    (*_session)->commit();
    return PL_unify(_out_pl, _session_pl);
}

auto rollback(term_t _session_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    auto& _session = ::get_handle<zpt::storage::session>(_session_pl, &::_session_blob);
    (*_session)->rollback();
    return PL_unify(_out_pl, _session_pl);
}

/**
 * @brief Executes a raw statement on a session or a database (dispatched by handle type).
 */
auto sql(term_t _owner_pl /*+*/, term_t _statement_pl /*+*/, term_t _result_pl /*-*/) -> foreign_t {
    auto _statement = ::string_of(_statement_pl);
    if (::blob_type_of(_owner_pl) == &::_session_blob) {
        auto& _session = ::get_handle<zpt::storage::session>(_owner_pl, &::_session_blob);
        return ::push_handle(_result_pl, (*_session)->sql(_statement), &::_result_blob);
    }
    auto& _database = ::get_handle<zpt::storage::database>(_owner_pl, &::_database_blob);
    return ::push_handle(_result_pl, (*_database)->sql(_statement), &::_result_blob);
}

auto database(term_t _session_pl /*+*/, term_t _name_pl /*+*/, term_t _database_pl /*-*/)
  -> foreign_t {
    auto& _session = ::get_handle<zpt::storage::session>(_session_pl, &::_session_blob);
    return ::push_handle(_database_pl, (*_session)->database(::string_of(_name_pl)),
                         &::_database_blob);
}

auto collection(term_t _database_pl /*+*/, term_t _name_pl /*+*/, term_t _collection_pl /*-*/)
  -> foreign_t {
    auto& _database = ::get_handle<zpt::storage::database>(_database_pl, &::_database_blob);
    return ::push_handle(_collection_pl, (*_database)->collection(::string_of(_name_pl)),
                         &::_collection_blob);
}

auto backup(term_t _database_pl /*+*/, term_t _path_pl /*+*/, term_t _size_pl /*-*/) -> foreign_t {
    auto& _database = ::get_handle<zpt::storage::database>(_database_pl, &::_database_blob);
    auto _path = std::filesystem::path{ ::string_of(_path_pl) };
    return PL_unify_integer(_size_pl, static_cast<long>((*_database)->backup(_path)));
}

auto restore(term_t _database_pl /*+*/, term_t _path_pl /*+*/, term_t _size_pl /*-*/) -> foreign_t {
    auto& _database = ::get_handle<zpt::storage::database>(_database_pl, &::_database_blob);
    auto _path = std::filesystem::path{ ::string_of(_path_pl) };
    return PL_unify_integer(_size_pl, static_cast<long>((*_database)->restore(_path)));
}

/**
 * @brief Creates an insert action on a collection, or adds a document to an insert action.
 */
auto add(term_t _owner_pl /*+*/, term_t _document_pl /*+*/, term_t _action_pl /*-*/) -> foreign_t {
    if (::blob_type_of(_owner_pl) == &::_collection_blob) {
        auto& _collection =
          ::get_handle<zpt::storage::collection>(_owner_pl, &::_collection_blob);
        return ::push_handle(_action_pl, (*_collection)->add(::json_of(_document_pl)),
                             &::_action_blob);
    }
    auto& _action = ::get_handle<zpt::storage::action>(_owner_pl, &::_action_blob);
    (*_action)->add(::json_of(_document_pl));
    return PL_unify(_action_pl, _owner_pl);
}

/**
 * @brief Creates an update action on a collection, or sets criteria on an action.
 */
auto modify(term_t _owner_pl /*+*/, term_t _search_pl /*+*/, term_t _action_pl /*-*/) -> foreign_t {
    if (::blob_type_of(_owner_pl) == &::_collection_blob) {
        auto& _collection =
          ::get_handle<zpt::storage::collection>(_owner_pl, &::_collection_blob);
        return ::push_handle(_action_pl, (*_collection)->modify(::json_of(_search_pl)),
                             &::_action_blob);
    }
    auto& _action = ::get_handle<zpt::storage::action>(_owner_pl, &::_action_blob);
    (*_action)->modify(::json_of(_search_pl));
    return PL_unify(_action_pl, _owner_pl);
}

/**
 * @brief Creates a delete action on a collection, or sets criteria on an action.
 */
auto remove_documents(term_t _owner_pl /*+*/,
                      term_t _search_pl /*+*/,
                      term_t _action_pl /*-*/) -> foreign_t {
    if (::blob_type_of(_owner_pl) == &::_collection_blob) {
        auto& _collection =
          ::get_handle<zpt::storage::collection>(_owner_pl, &::_collection_blob);
        return ::push_handle(_action_pl, (*_collection)->remove(::json_of(_search_pl)),
                             &::_action_blob);
    }
    auto& _action = ::get_handle<zpt::storage::action>(_owner_pl, &::_action_blob);
    (*_action)->remove(::json_of(_search_pl));
    return PL_unify(_action_pl, _owner_pl);
}

/**
 * @brief Creates a replace action on a collection, or sets the replacement on an action.
 */
auto replace(term_t _owner_pl /*+*/,
             term_t _id_pl /*+*/,
             term_t _document_pl /*+*/,
             term_t _action_pl /*-*/) -> foreign_t {
    if (::blob_type_of(_owner_pl) == &::_collection_blob) {
        auto& _collection =
          ::get_handle<zpt::storage::collection>(_owner_pl, &::_collection_blob);
        return ::push_handle(
          _action_pl, (*_collection)->replace(::string_of(_id_pl), ::json_of(_document_pl)),
          &::_action_blob);
    }
    auto& _action = ::get_handle<zpt::storage::action>(_owner_pl, &::_action_blob);
    (*_action)->replace(::string_of(_id_pl), ::json_of(_document_pl));
    return PL_unify(_action_pl, _owner_pl);
}

/**
 * @brief Creates a find action on a collection, or adds criteria to an action.
 */
auto find(term_t _owner_pl /*+*/, term_t _search_pl /*+*/, term_t _action_pl /*-*/) -> foreign_t {
    if (::blob_type_of(_owner_pl) == &::_collection_blob) {
        auto& _collection =
          ::get_handle<zpt::storage::collection>(_owner_pl, &::_collection_blob);
        return ::push_handle(_action_pl, (*_collection)->find(::json_of(_search_pl)),
                             &::_action_blob);
    }
    auto& _action = ::get_handle<zpt::storage::action>(_owner_pl, &::_action_blob);
    (*_action)->find(::json_of(_search_pl));
    return PL_unify(_action_pl, _owner_pl);
}

auto count(term_t _collection_pl /*+*/, term_t _count_pl /*-*/) -> foreign_t {
    auto& _collection =
      ::get_handle<zpt::storage::collection>(_collection_pl, &::_collection_blob);
    return PL_unify_integer(_count_pl, static_cast<long>((*_collection)->count()));
}

auto count_with_search(term_t _collection_pl /*+*/,
                       term_t _search_pl /*+*/,
                       term_t _count_pl /*-*/) -> foreign_t {
    auto& _collection =
      ::get_handle<zpt::storage::collection>(_collection_pl, &::_collection_blob);
    return PL_unify_integer(_count_pl,
                            static_cast<long>((*_collection)->count(::json_of(_search_pl))));
}

auto set(term_t _action_pl /*+*/,
         term_t _attribute_pl /*+*/,
         term_t _value_pl /*+*/,
         term_t _out_pl /*-*/) -> foreign_t {
    auto& _action = ::get_handle<zpt::storage::action>(_action_pl, &::_action_blob);
    (*_action)->set(::string_of(_attribute_pl), ::json_of(_value_pl));
    return PL_unify(_out_pl, _action_pl);
}

auto unset(term_t _action_pl /*+*/, term_t _attribute_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    auto& _action = ::get_handle<zpt::storage::action>(_action_pl, &::_action_blob);
    (*_action)->unset(::string_of(_attribute_pl));
    return PL_unify(_out_pl, _action_pl);
}

auto patch(term_t _action_pl /*+*/, term_t _document_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    auto& _action = ::get_handle<zpt::storage::action>(_action_pl, &::_action_blob);
    (*_action)->patch(::json_of(_document_pl));
    return PL_unify(_out_pl, _action_pl);
}

auto sort(term_t _action_pl /*+*/,
          term_t _attribute_pl /*+*/,
          term_t _ascending_pl /*+*/,
          term_t _out_pl /*-*/) -> foreign_t {
    auto& _action = ::get_handle<zpt::storage::action>(_action_pl, &::_action_blob);
    auto _ascending = ::json_of(_ascending_pl);
    expect(_ascending->is_bool() ||
             (_ascending->is_string() &&
              (_ascending->string() == "true" || _ascending->string() == "false")),
           "`zpt_storage_sort`'s third parameter must be a boolean");
    auto _asc = _ascending->is_bool() ? _ascending->boolean() : _ascending->string() == "true";
    (*_action)->sort(::string_of(_attribute_pl), _asc);
    return PL_unify(_out_pl, _action_pl);
}

auto fields(term_t _action_pl /*+*/, term_t _fields_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    auto& _action = ::get_handle<zpt::storage::action>(_action_pl, &::_action_blob);
    (*_action)->fields(::json_of(_fields_pl));
    return PL_unify(_out_pl, _action_pl);
}

auto offset(term_t _action_pl /*+*/, term_t _rows_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    auto& _action = ::get_handle<zpt::storage::action>(_action_pl, &::_action_blob);
    (*_action)->offset(::size_of(_rows_pl));
    return PL_unify(_out_pl, _action_pl);
}

auto limit(term_t _action_pl /*+*/, term_t _rows_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    auto& _action = ::get_handle<zpt::storage::action>(_action_pl, &::_action_blob);
    (*_action)->limit(::size_of(_rows_pl));
    return PL_unify(_out_pl, _action_pl);
}

auto bind(term_t _action_pl /*+*/, term_t _map_pl /*+*/, term_t _out_pl /*-*/) -> foreign_t {
    auto& _action = ::get_handle<zpt::storage::action>(_action_pl, &::_action_blob);
    (*_action)->bind(::json_of(_map_pl));
    return PL_unify(_out_pl, _action_pl);
}

auto execute(term_t _action_pl /*+*/, term_t _result_pl /*-*/) -> foreign_t {
    auto& _action = ::get_handle<zpt::storage::action>(_action_pl, &::_action_blob);
    return ::push_handle(_result_pl, (*_action)->execute(), &::_result_blob);
}

auto fetch(term_t _result_pl /*+*/, term_t _documents_pl /*-*/) -> foreign_t {
    auto& _result = ::get_handle<zpt::storage::result>(_result_pl, &::_result_blob);
    return ::unify_json(_documents_pl, (*_result)->fetch());
}

auto fetch_amount(term_t _result_pl /*+*/,
                 term_t _amount_pl /*+*/,
                 term_t _documents_pl /*-*/) -> foreign_t {
    auto& _result = ::get_handle<zpt::storage::result>(_result_pl, &::_result_blob);
    return ::unify_json(_documents_pl, (*_result)->fetch(::size_of(_amount_pl)));
}

auto generated_id(term_t _result_pl /*+*/, term_t _id_pl /*-*/) -> foreign_t {
    auto& _result = ::get_handle<zpt::storage::result>(_result_pl, &::_result_blob);
    return ::unify_json(_id_pl, (*_result)->generated_id());
}

auto result_count(term_t _result_pl /*+*/, term_t _count_pl /*-*/) -> foreign_t {
    auto& _result = ::get_handle<zpt::storage::result>(_result_pl, &::_result_blob);
    return PL_unify_integer(_count_pl, static_cast<long>((*_result)->count()));
}

auto status(term_t _result_pl /*+*/, term_t _status_pl /*-*/) -> foreign_t {
    auto& _result = ::get_handle<zpt::storage::result>(_result_pl, &::_result_blob);
    return PL_unify_integer(_status_pl, static_cast<long>((*_result)->status()));
}

auto message(term_t _result_pl /*+*/, term_t _message_pl /*-*/) -> foreign_t {
    auto& _result = ::get_handle<zpt::storage::result>(_result_pl, &::_result_blob);
    return PL_unify_string_chars(_message_pl, (*_result)->message().data());
}

auto to_json(term_t _result_pl /*+*/, term_t _json_pl /*-*/) -> foreign_t {
    auto& _result = ::get_handle<zpt::storage::result>(_result_pl, &::_result_blob);
    return ::unify_json(_json_pl, (*_result)->to_json());
}

auto close_connection(term_t _connection_pl /*+*/) -> foreign_t {
    auto& _connection = ::get_handle<zpt::storage::connection>(_connection_pl, &::_connection_blob);
    (*_connection)->close();
    return TRUE;
}
} // namespace

/**
 * @brief Registers all `zpt_storage_*` foreign predicates with the SWI-Prolog engine.
 * @return void
 */
auto zpt::prolog::bindings::storage::register_bindings() -> void {
    PL_register_foreign("zpt_storage_connect", 2, (void*)::connect, 0);
    PL_register_foreign("zpt_storage_connect", 3, (void*)::connect_named, 0);
    PL_register_foreign("zpt_storage_session", 2, (void*)::session, 0);
    PL_register_foreign("zpt_storage_is_open", 1, (void*)::is_open, 0);
    PL_register_foreign("zpt_storage_begin", 2, (void*)::begin, 0);
    PL_register_foreign("zpt_storage_commit", 2, (void*)::commit, 0);
    PL_register_foreign("zpt_storage_rollback", 2, (void*)::rollback, 0);
    PL_register_foreign("zpt_storage_sql", 3, (void*)::sql, 0);
    PL_register_foreign("zpt_storage_database", 3, (void*)::database, 0);
    PL_register_foreign("zpt_storage_collection", 3, (void*)::collection, 0);
    PL_register_foreign("zpt_storage_backup", 3, (void*)::backup, 0);
    PL_register_foreign("zpt_storage_restore", 3, (void*)::restore, 0);
    PL_register_foreign("zpt_storage_add", 3, (void*)::add, 0);
    PL_register_foreign("zpt_storage_modify", 3, (void*)::modify, 0);
    PL_register_foreign("zpt_storage_remove", 3, (void*)::remove_documents, 0);
    PL_register_foreign("zpt_storage_replace", 4, (void*)::replace, 0);
    PL_register_foreign("zpt_storage_find", 3, (void*)::find, 0);
    PL_register_foreign("zpt_storage_count", 2, (void*)::count, 0);
    PL_register_foreign("zpt_storage_count", 3, (void*)::count_with_search, 0);
    PL_register_foreign("zpt_storage_set", 4, (void*)::set, 0);
    PL_register_foreign("zpt_storage_unset", 3, (void*)::unset, 0);
    PL_register_foreign("zpt_storage_patch", 3, (void*)::patch, 0);
    PL_register_foreign("zpt_storage_sort", 4, (void*)::sort, 0);
    PL_register_foreign("zpt_storage_fields", 3, (void*)::fields, 0);
    PL_register_foreign("zpt_storage_offset", 3, (void*)::offset, 0);
    PL_register_foreign("zpt_storage_limit", 3, (void*)::limit, 0);
    PL_register_foreign("zpt_storage_bind", 3, (void*)::bind, 0);
    PL_register_foreign("zpt_storage_execute", 2, (void*)::execute, 0);
    PL_register_foreign("zpt_storage_fetch", 2, (void*)::fetch, 0);
    PL_register_foreign("zpt_storage_fetch", 3, (void*)::fetch_amount, 0);
    PL_register_foreign("zpt_storage_generated_id", 2, (void*)::generated_id, 0);
    PL_register_foreign("zpt_storage_result_count", 2, (void*)::result_count, 0);
    PL_register_foreign("zpt_storage_status", 2, (void*)::status, 0);
    PL_register_foreign("zpt_storage_message", 2, (void*)::message, 0);
    PL_register_foreign("zpt_storage_to_json", 2, (void*)::to_json, 0);
    PL_register_foreign("zpt_storage_close", 1, (void*)::close_connection, 0);
}

/**
 * @brief SWI-Prolog library initializer for the storage predicates.
 *
 * Entry point for SWI's own loader: `use_foreign_library` on this library calls
 * this function, which delegates to
 * `zpt::prolog::bindings::storage::register_bindings`.
 *
 * @return install_t SWI-Prolog install_t handle
 */
extern "C" auto install_libzapata_bridge_prolog_bindings_storage() -> install_t {
    zpt::prolog::bindings::storage::register_bindings();
}
