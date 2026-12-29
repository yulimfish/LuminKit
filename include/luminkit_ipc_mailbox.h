/*
 * luminkit_ipc_mailbox.h — Layered lightweight JSON mailbox IPC bridge for
 *                          Vela QuickApps (fallback when ADR-CAN-014 is absent).
 *
 * Protocol (fixed single overwritten file per app, <= 4096 bytes):
 *   Request:  internal://files/luminkit_ipc_req.json
 *   Response: internal://files/luminkit_ipc_ack.json (written to same directory)
 *
 * Polling:
 *   - Fast path (2,000 ms): stat() known mailboxes; read/parse only on change.
 *   - Slow path (30,000 ms + once on activate): opendir/readdir discovery.
 *   - Also drives luminkit_core_sched_tick() for optional exact-timestamp jobs.
 */
#ifndef LUMINKIT_IPC_MAILBOX_H
#define LUMINKIT_IPC_MAILBOX_H

#include <stdint.h>
#include "canopus_services.h"
#include "luminkit_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LUMINKIT_IPC_REQ_FILENAME  "luminkit_ipc_req.json"
#define LUMINKIT_IPC_ACK_FILENAME  "luminkit_ipc_ack.json"
#define LUMINKIT_IPC_MAX_BYTES     4096u
#define LUMINKIT_IPC_MAX_MAILBOXES 16u
#define LUMINKIT_IPC_FAST_POLL_MS  2000u
#define LUMINKIT_IPC_DISCOVER_MS   30000u

int32_t luminkit_ipc_mailbox_start(const struct canopus_context_v1 *ctx);
void luminkit_ipc_mailbox_stop(const struct canopus_context_v1 *ctx);

/* Directly process one mailbox poll cycle (useful for host unit tests). */
void luminkit_ipc_mailbox_poll(const struct canopus_context_v1 *ctx,
                               uint32_t now_utc_sec,
                               int force_discover);

/* Direct JSON request processor (returns ACK length written to out_ack). */
int32_t luminkit_ipc_process_json(const char *json,
                                  uint32_t json_len,
                                  char *out_ack,
                                  uint32_t out_cap);

#ifdef LUMINKIT_HOST_TEST
void luminkit_ipc_host_reset(void);
#endif

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_IPC_MAILBOX_H */
