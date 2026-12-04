#pragma once

#include <zapata/prolog/prolog.h>

namespace zpt {
namespace prolog {
namespace bindings {
/**
 * @brief Prolog bindings for the generic storage connector chain.
 *
 * Exposes the fluent connection → session → database → collection → action →
 * result chain as `zpt_storage_*` predicates; handles travel as SWI blobs.
 */
namespace storage {

/**
 * @brief Registers all `zpt_storage_*` foreign predicates with the SWI-Prolog engine.
 * @return void
 */
auto register_bindings() -> void;
} // namespace storage
} // namespace bindings
} // namespace prolog
} // namespace zpt
