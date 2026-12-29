/*
 * quickapp_bridge.c — QuickApp Native Feature bridge coordinator (ADR-CAN-014).
 *
 * Probes Supervisor support for CANOPUS_SVC_QUICKAPP (group 15) and delegates
 * exact-target Feature descriptor registration to the active target adapter.
 *
 * Important safety boundary:
 *   Canopus ADR-CAN-014 passes an exact-target firmware Feature description
 *   struct straight into firmware `feature_register_feature`. Until the
 *   exact ferry/QuickApp Feature descriptor ABI is verified on a target,
 *   adapters report LUMINKIT_BACKEND_STUB and return LUMINKIT_ERR_NOT_IMPLEMENTED
 *   rather than registering an unverified struct layout.
 */
#include "luminkit_quickapp.h"
#include "luminkit_core.h"

static struct luminkit_quickapp_status s_qa_status;

int32_t luminkit_quickapp_start(const struct canopus_context_v1 *ctx,
                                const struct luminkit_target_adapter *adapter)
{
    struct luminkit_config cfg;
    uint8_t probed_backend;
    int32_t rc = LUMINKIT_OK;

    s_qa_status.backend_state = LUMINKIT_BACKEND_UNSUPPORTED;
    s_qa_status.svc_present = 0u;
    s_qa_status.feature_bound = 0u;
    s_qa_status.reserved = 0u;
    s_qa_status.last_error = LUMINKIT_OK;

    if (ctx == 0 || adapter == 0) {
        s_qa_status.last_error = LUMINKIT_ERR_ARGUMENT;
        return LUMINKIT_ERR_ARGUMENT;
    }

    s_qa_status.svc_present =
        (canopus_services_has(ctx, CANOPUS_SVC_QUICKAPP, 1) &&
         ctx->quickapp != 0 &&
         ctx->quickapp->register_feature != 0) ? 1u : 0u;

    probed_backend = adapter->info.quickapp_backend;
    if (adapter->ops.quickapp_probe != 0) {
        (void)adapter->ops.quickapp_probe(ctx, &probed_backend);
    }
    s_qa_status.backend_state = probed_backend;

    luminkit_core_get_config(&cfg);
    if (!cfg.quickapp_enabled) {
        s_qa_status.last_error = LUMINKIT_ERR_DISABLED;
        return LUMINKIT_OK;
    }

    if (adapter->ops.quickapp_bind != 0) {
        rc = adapter->ops.quickapp_bind(ctx);
        if (rc == LUMINKIT_OK) {
            s_qa_status.feature_bound = 1u;
            s_qa_status.last_error = LUMINKIT_OK;
        } else {
            s_qa_status.feature_bound = 0u;
            s_qa_status.last_error = rc;
        }
    }

    /* QuickApp bridge stub/unavailability is non-fatal for core activation. */
    return LUMINKIT_OK;
}

void luminkit_quickapp_stop(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    /* Note: per ADR-CAN-014, registered Feature descriptions remain valid until
     * reboot; unloading stops future QuickApps from receiving them. */
    s_qa_status.feature_bound = 0u;
}

void luminkit_quickapp_get_status(struct luminkit_quickapp_status *out_status)
{
    if (out_status == 0) return;
    *out_status = s_qa_status;
}
