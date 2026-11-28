#pragma once

#include <zapata/prolog/prolog.h>

namespace zpt {
namespace prolog {
namespace bindings {
/**
 * @brief Prolog bindings for the JSON parser.
 */
namespace json {

/**
 * @brief Registers the `zpt_json_*` foreign predicates with the SWI-Prolog engine.
 * @return void
 */
auto register_bindings() -> void;
} // namespace json
} // namespace bindings
} // namespace prolog
} // namespace zpt
