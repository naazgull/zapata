#pragma once

#include <zapata/lua/lua.h>

namespace zpt {
namespace lua {
namespace bindings {
/**
 * @brief Lua bindings for the generic storage connector chain.
 *
 * Exposes `zpt.storage.connect(config[, connector])` plus the fluent
 * connection → session → database → collection → action → result chain as
 * Lua userdata with per-class metatables.
 */
namespace storage {

/**
 * @brief Opens a storage connection through `zpt::make_connection`.
 * @param _state The Lua state; stack: config table, optional connector name.
 * @return The number of results pushed onto the stack (the connection).
 */
auto connect(lua_State* _state) -> int;

/** @brief Returns a new session over the connection at stack slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto connection_session(lua_State* _state) -> int;
/** @brief Closes the connection at stack slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto connection_close(lua_State* _state) -> int;

/** @brief Whether the session at stack slot 1 is open.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto session_is_open(lua_State* _state) -> int;
/** @brief Begins a transaction on the session at stack slot 1; returns the session.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto session_begin(lua_State* _state) -> int;
/** @brief Executes the raw statement (stack slot 2) on the session at slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack (the result). */
auto session_sql(lua_State* _state) -> int;
/** @brief Commits the transaction on the session at stack slot 1; returns the session.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto session_commit(lua_State* _state) -> int;
/** @brief Rolls back the transaction on the session at stack slot 1; returns the session.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto session_rollback(lua_State* _state) -> int;
/** @brief Returns the database named at stack slot 2 over the session at slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto session_database(lua_State* _state) -> int;

/** @brief Executes the raw statement (stack slot 2) on the database at slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack (the result). */
auto database_sql(lua_State* _state) -> int;
/** @brief Returns the collection named at stack slot 2 in the database at slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto database_collection(lua_State* _state) -> int;
/** @brief Backs up the database at slot 1 to the path at stack slot 2.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack (backup size). */
auto database_backup(lua_State* _state) -> int;
/** @brief Restores the database at slot 1 from the path at stack slot 2.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack (restored size). */
auto database_restore(lua_State* _state) -> int;

/** @brief Creates an insert action on the collection at slot 1 with the document at slot 2.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack (the action). */
auto collection_add(lua_State* _state) -> int;
/** @brief Creates an update action on the collection at slot 1 with the search at slot 2.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack (the action). */
auto collection_modify(lua_State* _state) -> int;
/** @brief Creates a delete action on the collection at slot 1 with the search at slot 2.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack (the action). */
auto collection_remove(lua_State* _state) -> int;
/** @brief Creates a replace action on the collection at slot 1 for the id and document at slots
 * 2-3.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack (the action). */
auto collection_replace(lua_State* _state) -> int;
/** @brief Creates a find action on the collection at slot 1 with the search at slot 2.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack (the action). */
auto collection_find(lua_State* _state) -> int;
/** @brief Counts documents in the collection at slot 1, optionally matching the search at slot 2.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto collection_count(lua_State* _state) -> int;

/** @brief Adds the document at slot 2 to the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_add(lua_State* _state) -> int;
/** @brief Sets the search criteria at slot 2 on the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_modify(lua_State* _state) -> int;
/** @brief Sets the delete criteria at slot 2 on the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_remove(lua_State* _state) -> int;
/** @brief Sets the replacement id and document (slots 2-3) on the action at slot 1; returns the
 * action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_replace(lua_State* _state) -> int;
/** @brief Adds the find criteria at slot 2 to the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_find(lua_State* _state) -> int;
/** @brief Sets field (slot 2) to value (slot 3) on the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_set(lua_State* _state) -> int;
/** @brief Unsets field (slot 2) on the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_unset(lua_State* _state) -> int;
/** @brief Applies the partial document at slot 2 on the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_patch(lua_State* _state) -> int;
/** @brief Sorts by attribute (slot 2), direction (slot 3, default ascending); returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_sort(lua_State* _state) -> int;
/** @brief Selects the fields (slot 2) on the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_fields(lua_State* _state) -> int;
/** @brief Skips the row count (slot 2) on the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_offset(lua_State* _state) -> int;
/** @brief Limits to the row count (slot 2) on the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_limit(lua_State* _state) -> int;
/** @brief Binds the parameter map (slot 2) on the action at slot 1; returns the action.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto action_bind(lua_State* _state) -> int;
/** @brief Executes the action at slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack (the result). */
auto action_execute(lua_State* _state) -> int;

/** @brief Fetches documents from the result at slot 1, amount at slot 2 (default all).
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto result_fetch(lua_State* _state) -> int;
/** @brief Pushes the generated ids of the result at slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto result_generated_id(lua_State* _state) -> int;
/** @brief Pushes the row count of the result at slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto result_count(lua_State* _state) -> int;
/** @brief Pushes the status code of the result at slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto result_status(lua_State* _state) -> int;
/** @brief Pushes the status message of the result at slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto result_message(lua_State* _state) -> int;
/** @brief Pushes the JSON representation of the result at slot 1.
 * @param _state The Lua state.
 * @return The number of results pushed onto the stack. */
auto result_to_json(lua_State* _state) -> int;

/**
 * @brief Registers the `zpt.storage` Lua module and its chain metatables.
 * @param _state The Lua state to register the module on.
 * @return void
 */
auto register_bindings(lua_State* _state) -> void;
} // namespace storage
} // namespace bindings
} // namespace lua
} // namespace zpt
