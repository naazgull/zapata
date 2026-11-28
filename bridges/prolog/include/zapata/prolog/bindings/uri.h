#pragma once

#include <zapata/prolog/prolog.h>

namespace zpt {
namespace prolog {
namespace bindings {
/**
 * @brief Prolog bindings for the URI parser.
 */
namespace uri {

/**
 * @brief Registers the `zpt_uri_*` foreign predicates with the SWI-Prolog engine.
 * @return void
 */
auto register_bindings() -> void;
} // namespace uri
} // namespace bindings
} // namespace prolog
} // namespace zpt
