/*
 * luminkit_bus.h — Inter-module Canopus bus bridge (discovery & command dispatch).
 */
#ifndef LUMINKIT_BUS_H
#define LUMINKIT_BUS_H

#include <stdint.h>
#include "canopus_services.h"

#ifdef __cplusplus
extern "C" {
#endif

int32_t luminkit_bus_start(const struct canopus_context_v1 *ctx);
void luminkit_bus_announce_ready(const struct canopus_context_v1 *ctx);
void luminkit_bus_stop(const struct canopus_context_v1 *ctx);
int luminkit_bus_is_ready(void);

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_BUS_H */
