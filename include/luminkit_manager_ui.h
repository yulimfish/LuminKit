/*
 * luminkit_manager_ui.h — Canopus Manager-only configuration & diagnostics UI.
 *
 * Registers ONLY through ctx->ui->set_entry / canopus_ui_set_localized_entry.
 * Never registers a launcher icon or native app.
 */
#ifndef LUMINKIT_MANAGER_UI_H
#define LUMINKIT_MANAGER_UI_H

#include <stdint.h>
#include "canopus_services.h"

#ifdef __cplusplus
extern "C" {
#endif

int32_t luminkit_manager_ui_register(const struct canopus_context_v1 *ctx);
void luminkit_manager_ui_unregister(const struct canopus_context_v1 *ctx);
uint8_t luminkit_manager_ui_is_open(void);
uint32_t luminkit_manager_ui_render_gen(void);

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_MANAGER_UI_H */
