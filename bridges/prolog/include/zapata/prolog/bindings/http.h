#pragma once

#include <zapata/prolog/prolog.h>

namespace zpt {
namespace prolog {
namespace bindings {
/**
 * @brief Prolog bindings for the HTTP parser.
 */
namespace http {

/**
 * @brief Registers the `zpt_http_*` foreign predicates with the SWI-Prolog engine.
 * @return void
 */
auto register_bindings() -> void;
} // namespace http
} // namespace bindings
} // namespace prolog
} // namespace zpt
