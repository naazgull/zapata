#pragma once

#include <zapata/prolog/prolog.h>

namespace zpt {
namespace prolog {
namespace bindings {
/**
 * @brief Prolog bindings for the functional expression parser.
 */
namespace functional {

/**
 * @brief Registers the `zpt_functional_*` foreign predicates with the SWI-Prolog engine.
 * @return void
 */
auto register_bindings() -> void;
} // namespace functional
} // namespace bindings
} // namespace prolog
} // namespace zpt
