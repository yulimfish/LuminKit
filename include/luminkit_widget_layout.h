/*
 * luminkit_widget_layout.h — Portable layout solver, validation, deck packer,
 * and deterministic node-pool declarations shared by Core and target adapters.
 */
#ifndef LUMINKIT_WIDGET_LAYOUT_H
#define LUMINKIT_WIDGET_LAYOUT_H

#include <stdint.h>
#include "luminkit_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

struct luminkit_resolved_node {
    int32_t x; /* top-left X relative to parent content box top-left */
    int32_t y; /* top-left Y relative to parent content box top-left */
    int32_t w;
    int32_t h;
};

struct luminkit_resolved_canvas {
    int32_t card_w;
    int32_t card_h;
    struct luminkit_resolved_node nodes[LUMINKIT_WIDGET_MAX_NODES];
};

int32_t luminkit_widget_canvas_validate(const struct luminkit_widget_canvas_v1 *canvas);
int32_t luminkit_widget_patch_validate(const struct luminkit_widget_patch_v1 *patch);

int32_t luminkit_widget_resolve_coord(int32_t spec,
                                      int32_t parent_span,
                                      int32_t fallback);

void luminkit_widget_layout_solve(const struct luminkit_widget_canvas_v1 *canvas,
                                  const struct luminkit_widget_node_v1 *nodes,
                                  uint32_t node_count,
                                  int32_t deck_width,
                                  int32_t default_height,
                                  struct luminkit_resolved_canvas *out);

void luminkit_widget_deck_pack(const int32_t *card_w,
                               const int32_t *card_h,
                               const uint8_t *inline_flags,
                               const uint8_t *margins,
                               uint32_t count,
                               int32_t deck_width,
                               int32_t default_gap,
                               int32_t *out_x,
                               int32_t *out_y,
                               int32_t *out_total_h);

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_WIDGET_LAYOUT_H */
