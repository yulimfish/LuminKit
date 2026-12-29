/*
 * luminkit_quickapp.h — QuickApp Native Feature bridge abstraction (ADR-CAN-014).
 *
 * Manages runtime probing and binding of the `@app-module/luminkit` Feature
 * bridge via `ctx->quickapp->register_feature` on targets that provide
 * CANOPUS_SVC_QUICKAPP (currently p67 3.101.043 in Canopus), while cleanly
 * reporting pending status on targets without CANOPUS_SVC_QUICKAPP (q66).
 */
#ifndef LUMINKIT_QUICKAPP_H
#define LUMINKIT_QUICKAPP_H

#include <stdint.h>
#include "canopus_services.h"
#include "luminkit_target.h"

#ifdef __cplusplus
extern "C" {
#endif

struct luminkit_quickapp_status {
    uint8_t backend_state; /* enum luminkit_backend_state */
    uint8_t svc_present;   /* 1 if CANOPUS_SVC_QUICKAPP >= 1 on Supervisor */
    uint8_t feature_bound; /* 1 if @app-module/luminkit Feature was registered */
    uint8_t reserved;
    int32_t last_error;
};

int32_t luminkit_quickapp_start(const struct canopus_context_v1 *ctx,
                                const struct luminkit_target_adapter *adapter);
void luminkit_quickapp_stop(const struct canopus_context_v1 *ctx);
void luminkit_quickapp_get_status(struct luminkit_quickapp_status *out_status);

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_QUICKAPP_H */
