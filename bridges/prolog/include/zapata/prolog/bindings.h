#include <zapata/prolog/prolog.h>

namespace zpt {
namespace prolog {
namespace bindings {
/**
 * @brief Registers all core `zpt_*` foreign predicates with the SWI-Prolog engine.
 *
 * Called by the base bindings plugin's load callback; also reachable through
 * SWI's own loader via `install_libzapata_bridge_prolog_bindings`.
 *
 * @return void
 */
auto register_bindings() -> void;
} // namespace bindings
} // namespace prolog
} // namespace zpt
