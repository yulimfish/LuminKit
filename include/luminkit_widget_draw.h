/*
 * luminkit_widget_draw.h — Portable 2D anti-aliased vector & gradient rasterizer
 * for LuminKit ABI 1.4 LUMINKIT_WNODE_DRAW surfaces (ARGB8888).
 */
#ifndef LUMINKIT_WIDGET_DRAW_H
#define LUMINKIT_WIDGET_DRAW_H

#include <stdint.h>
#include "luminkit_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Rasterizes cmd_count commands into an ARGB8888 buffer (0xAARRGGBB).
 * stride_px is the row stride in 32-bit pixels (>= w). Clears buffer first. */
void luminkit_widget_draw_render(uint32_t *pixels,
                                 int32_t w,
                                 int32_t h,
                                 int32_t stride_px,
                                 const struct luminkit_draw_cmd_v1 *cmds,
                                 uint32_t cmd_count);

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_WIDGET_DRAW_H */
