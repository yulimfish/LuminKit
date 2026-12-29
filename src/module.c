/*
 * module.c — Canopus ABI 2 module entry for LuminKit.
 *
 * Design invariant:
 *   - No native app registration (`flags = 0u`, `publish_native_app = 0`,
 *     never invokes `ctx->launcher->register_app`).
 *   - Configurable exclusively inside Canopus Manager via `ctx->ui->set_entry`.
 *   - Resident after activation so consumer modules and QuickApps keep a
 *     stable service endpoint across their lifecycles.
 */
#include "canopus_module_entry.h"
#include "luminkit_abi.h"
#include "luminkit_bus.h"
#include "luminkit_core.h"
#include "luminkit_ipc_mailbox.h"
#include "luminkit_manager_ui.h"
#include "luminkit_quickapp.h"
#include "luminkit_target.h"

#define LUMINKIT_MODULE_ID      "luminkit"
#define LUMINKIT_MODULE_VERSION "0.1.0"
#define LUMINKIT_BUILD_ID       "luminkit-arch-v1"

#ifndef CANOPUS_TARGET_ID
#define CANOPUS_TARGET_ID "host-test"
#endif

#if defined(__arm__) && defined(__ELF__)
__attribute__((used, section(".luminkit.target")))
static const char s_luminkit_artifact_target[48] = CANOPUS_TARGET_ID;
#endif

static int32_t luminkit_prepare(const struct canopus_context_v1 *ctx)
{
    const struct luminkit_target_adapter *adapter = luminkit_target_get();
    return luminkit_core_prepare(ctx, adapter);
}

static int32_t luminkit_activate(const struct canopus_context_v1 *ctx)
{
    const struct luminkit_target_adapter *adapter = luminkit_target_get();
    struct luminkit_quickapp_status qa_status;
    int32_t rc;

    rc = luminkit_core_activate(ctx, adapter);
    if (rc != LUMINKIT_OK) return rc;

    rc = luminkit_bus_start(ctx);
    /* Bus is the primary inter-module channel; warn via log if absent, but
     * do not fail activation on stripped headless test Supervisors. */
    if (rc != LUMINKIT_OK && ctx != 0 && ctx->log != 0 && ctx->log->warn != 0) {
        ctx->log->warn(ctx, "luminkit: bus unavailable");
    }

    (void)luminkit_quickapp_start(ctx, adapter);
    luminkit_quickapp_get_status(&qa_status);
    luminkit_core_set_bridge_state(luminkit_bus_is_ready() ? 1u : 0u,
                                   qa_status.feature_bound,
                                   qa_status.backend_state);

    /* Register Manager-only configuration page (no launcher icon). */
    (void)luminkit_manager_ui_register(ctx);

    /* Start layered QuickApp JSON mailbox bridge + exact-timestamp scheduler pump. */
    (void)luminkit_ipc_mailbox_start(ctx);

    /* Announce readiness only after bus, QuickApp probe, bridge state, and
     * Manager UI are initialized so synchronous luminkit/ready callbacks see
     * accurate capabilities (including LUMINKIT_CAP_BUS_DISCOVERY). */
    luminkit_bus_announce_ready(ctx);

    if (ctx != 0 && ctx->log != 0 && ctx->log->info != 0) {
        ctx->log->info(ctx, "luminkit: activated");
    }
    luminkit_probe_log(ctx, "activated");
    return LUMINKIT_OK;
}

static int32_t luminkit_deactivate(const struct canopus_context_v1 *ctx)
{
    luminkit_probe_log(ctx, "deactivating");
    luminkit_ipc_mailbox_stop(ctx);
    luminkit_manager_ui_unregister(ctx);
    luminkit_quickapp_stop(ctx);
    luminkit_bus_stop(ctx);
    return luminkit_core_deactivate(ctx);
}

static int32_t luminkit_stop(const struct canopus_context_v1 *ctx)
{
    return luminkit_deactivate(ctx);
}

static int32_t luminkit_query(struct canopus_status_writer_v1 *writer)
{
    return luminkit_core_query_status_record(writer);
}

static const struct canopus_module_descriptor_v1 s_descriptor = {
    sizeof(struct canopus_module_descriptor_v1),
    CANOPUS_ABI_MAJOR,
    CANOPUS_ABI_MINOR,
    0u, /* NO native app / NO launcher registration */
    LUMINKIT_MODULE_ID,
    LUMINKIT_MODULE_VERSION,
    LUMINKIT_BUILD_ID,
    CANOPUS_TARGET_ID,
    luminkit_prepare,
    luminkit_activate,
    luminkit_deactivate,
    luminkit_stop,
    luminkit_query,
    0,
    0,
};

#ifndef LUMINKIT_HOST_TEST
CANOPUS_MODULE_ENTRY(s_descriptor)
#else
const struct canopus_module_descriptor_v1 *luminkit_host_descriptor(void)
{
    return &s_descriptor;
}
#endif
