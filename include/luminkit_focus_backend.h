/*
 * luminkit_focus_backend.h — Shared native Focus V2 / Super Island engine.
 *
 * Supports all verified firmware invocation modes without hardcoding raw
 * 0x0Cxxxxxx firmware addresses in ELF literal pools (addresses are parsed
 * from hex strings at runtime via luminkit_focus_parse_hex):
 *   - Mode A (SINGLE_HANDLE):
 *       xiaomi-band-10-pro-3.101.043 (scene=2, HyperOS 3)
 *       xiaomi-band-11-4.100.211     (scene=1, HyperOS 4, +0x140 zeroed)
 *   - Mode B (ANALYZE_INSERT_V9):
 *       xiaomi-band-10-3.1.33        (scene=2, 88B zeroed msg, void remove)
 *   - Mode C (ANALYZE_INSERT_V8_9P):
 *       xiaomi-band-9-pro-3.1.190    (scene=0, LVGL v8 icon header, heap_free)
 *
 * All functions are freestanding (no malloc, no libc printf, no 64-bit div).
 */
#ifndef LUMINKIT_FOCUS_BACKEND_H
#define LUMINKIT_FOCUS_BACKEND_H

#include <stdint.h>
#include "canopus_services.h"
#include "luminkit_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LUMINKIT_FOCUS_MSG_SIZE      88u
#define LUMINKIT_FOCUS_FALLBACK_DATE "20261226T093000"
#define LUMINKIT_FOCUS_DEFAULT_TZ_S  (8 * 3600) /* UTC+8 */

/* Sanity window for firmware clock_gettime(CLOCK_REALTIME):
 * 1995-01-01 .. 2100-01-01 (accepts Mirage 1999/2000 default RTC,
 * rejects 0, uptime seconds, and uint32_t-overflow garbage). */
#define LUMINKIT_FOCUS_CLOCK_MIN_SEC UINT32_C(788918400)
#define LUMINKIT_FOCUS_CLOCK_MAX_SEC UINT32_C(4102444800)

enum luminkit_focus_mode {
    LUMINKIT_FOCUS_MODE_SINGLE_HANDLE        = 1u,
    LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V9    = 2u,
    LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V8_9P = 3u,
};

/* Binary-exact firmware Focus V2 text slot (12 bytes on 32-bit ARM;
 * the following 4 bytes hold the next field's has_* boolean + padding). */
struct luminkit_focus_text {
    const char *chars;   /* +0x00 */
    uint8_t has_color;   /* +0x04 */
    uint8_t _pad_05;     /* +0x05 */
    uint8_t r;           /* +0x06 */
    uint8_t g;           /* +0x07 */
    uint8_t b;           /* +0x08 */
    uint8_t _pad_09[3];  /* +0x09..0x0B */
};

/* Binary-exact firmware Focus V2 body (0xC4 = 196 bytes on 32-bit ARM). */
struct luminkit_pb_focus_v2 {
    uint8_t scene;                              /* +0x00 */
    uint8_t _pad_01[3];                         /* +0x01..0x03 */
    const char *ticker;                         /* +0x04: never NULL/empty */
    struct luminkit_focus_text basic_title;     /* +0x08 */
    uint8_t has_basic_sub_title;                /* +0x14 */
    uint8_t _pad_15[3];                         /* +0x15..0x17 */
    struct luminkit_focus_text basic_sub_title; /* +0x18 */
    uint8_t has_basic_content;                  /* +0x24 */
    uint8_t _pad_25[3];                         /* +0x25..0x27 */
    struct luminkit_focus_text basic_content;   /* +0x28 */
    uint8_t has_basic_sub_content;              /* +0x34 */
    uint8_t _pad_35[3];                         /* +0x35..0x37 */
    struct luminkit_focus_text basic_sub_content; /* +0x38 */
    uint8_t has_basic_special_title;            /* +0x44 */
    uint8_t _pad_45[3];                         /* +0x45..0x47 */
    struct luminkit_focus_text basic_special_title; /* +0x48 */
    uint8_t _pad_54[8];                         /* +0x54..0x5B */
    uint8_t has_hint_info;                      /* +0x5C */
    uint8_t _pad_5d[3];                         /* +0x5D..0x5F */
    struct luminkit_focus_text hint_title;      /* +0x60 */
    uint8_t has_hint_sub_title;                 /* +0x6C */
    uint8_t _pad_6d[3];                         /* +0x6D..0x6F */
    struct luminkit_focus_text hint_sub_title;  /* +0x70 */
    uint8_t has_hint_content;                   /* +0x7C */
    uint8_t _pad_7d[3];                         /* +0x7D..0x7F */
    struct luminkit_focus_text hint_content;    /* +0x80 */
    uint8_t has_hint_sub_content;               /* +0x8C */
    uint8_t _pad_8d[3];                         /* +0x8D..0x8F */
    struct luminkit_focus_text hint_sub_content;/* +0x90 */
    uint8_t has_hint_special_title;             /* +0x9C */
    uint8_t _pad_9d[3];                         /* +0x9D..0x9F */
    struct luminkit_focus_text hint_special_title; /* +0xA0 */
    uint8_t _pad_ac[8];                         /* +0xAC..0xB3 */
    uint8_t has_progress;                       /* +0xB4 */
    uint8_t _pad_b5;                            /* +0xB5 */
    uint8_t progress;                           /* +0xB6: 0..100 */
    uint8_t _pad_b7[5];                         /* +0xB7..0xBB */
    uint8_t has_updatable;                      /* +0xBC */
    uint8_t updatable;                          /* +0xBD */
    uint8_t has_sequence;                       /* +0xBE */
    uint8_t _pad_bf;                            /* +0xBF */
    uint32_t sequence;                          /* +0xC0 */
};

/* Binary-exact firmware notify_data (0x160 = 352 bytes on 32-bit ARM).
 * Includes +0x140 (has_focus_v3) zero-pad required by HyperOS 4 (4.100.211). */
struct luminkit_pb_notify_data {
    const char *app_id;       /* +0x00 */
    const char *app_name;     /* +0x04 */
    const char *title;        /* +0x08 */
    uint32_t _pad_0c;         /* +0x0C */
    const char *text;         /* +0x10 */
    const char *date;         /* +0x14: "YYYYMMDDTHHMMSS" */
    uint32_t uid_num;         /* +0x18 */
    uint32_t _pad_1c;         /* +0x1C */
    const char *extra_tag;    /* +0x20 */
    uint8_t _pad_24[8];       /* +0x24..0x2B */
    const char *key;          /* +0x2C */
    uint8_t _pad_30[2];       /* +0x30..0x31 */
    uint8_t has_focus_v1;     /* +0x32: 0 */
    uint8_t _pad_33[0x21];    /* +0x33..0x53 */
    uint8_t has_focus_v2;     /* +0x54: 1 */
    uint8_t _pad_55[3];       /* +0x55..0x57 */
    struct luminkit_pb_focus_v2 focus_v2; /* +0x58..0x11B */
    uint8_t _pad_11c[0x24];   /* +0x11C..0x13F */
    uint8_t has_focus_v3;     /* +0x140: MUST be 0 on OS 4 */
    uint8_t _pad_141[0x1F];   /* +0x141..0x15F */
};

struct luminkit_focus_hw_cfg {
    uint8_t mode;             /* enum luminkit_focus_mode */
    uint8_t scene;            /* 2 on 10p, 1 on 11 (212px taxi), 0 on 10/9p */
    uint8_t is_lvgl_v8;       /* 1 on Band 9 Pro */
    uint8_t void_remove;      /* 1 when remove returns void (10 3.1.33 / 9p) */
    const char *handle_hex;   /* Mode A */
    const char *remove_hex;   /* Mode A/B (remove_message) or Mode C (remove_message_list) */
    const char *analyze_hex;  /* Mode B/C */
    const char *insert_hex;   /* Mode B/C */
    const char *heap_free_hex;/* Mode C */
    const char *clock_hex;    /* firmware clock_gettime(0, &ts) */
};

/* Host-test override hooks (unused in target builds). */
#ifdef LUMINKIT_HOST_TEST
struct luminkit_focus_host_ops {
    int (*handle_fn)(const void *notify_data);
    int (*remove_fn)(uint32_t uid_lo, uint32_t uid_hi, uint32_t id);
    void (*remove_list_fn)(uint32_t uid_lo, uint32_t uid_hi);
    void (*analyze_fn)(void *msg, const void *notify_data);
    void (*insert_fn)(const void *msg);
    void (*heap_free_fn)(void *ptr);
    int (*clock_gettime_fn)(uint32_t clock_id, void *ts);
};
void luminkit_focus_host_set_ops(const struct luminkit_focus_host_ops *ops);
void luminkit_focus_host_reset(void);
#endif

/* Pure utility helpers (unit-tested on host). */
uintptr_t luminkit_focus_parse_hex(const char *s);
uint64_t luminkit_focus_compose_uid(const char *app_id, uint32_t uid_num);
int luminkit_focus_owns_uid(uint64_t uid);
uint32_t luminkit_focus_sequence(void);
uint32_t luminkit_focus_key_to_uid_num(const char *island_key);
void luminkit_focus_format_date(char out[16], uint32_t utc_sec, int32_t tz_offset_sec);
uint32_t luminkit_focus_utf8_copy(char *dst, uint32_t cap, const char *src);
int luminkit_focus_sanitize_owner(char *dst, uint32_t cap, const char *owner_id);

/* Build LVGL v8 4-byte image header from width/height without 0x0Cxxxxxx literal. */
void luminkit_focus_encode_lvgl_v8_hdr(uint8_t out_hdr[4], uint16_t w, uint16_t h);

/* Dynamic multi-app icon staging to /data/app/notifications/{icon,small}/<owner>.bin */
int32_t luminkit_focus_stage_icon(const struct canopus_context_v1 *ctx,
                                  const char *owner_id,
                                  const char *icon_path,
                                  const char *small_icon_path,
                                  uint8_t is_lvgl_v8);

/* Stage a normal notification icon for LVGL v8 (Band 9 Pro 3.1.190):
 * - LVGL v9/v8 96x96 (full >= hdr+36864 B) -> 48x48 LVGL v8 cf=5 (9,220 B)
 * - LVGL v9 non-96x96 (e.g. 48x48) -> header-only LVGL v8 cf=5 transcode
 * - Already LVGL v8 (non-96x96) or unknown format -> passthrough (out_path = src_path) */
int32_t luminkit_focus_stage_notify_icon_v8(const struct canopus_context_v1 *ctx,
                                            const char *owner_id,
                                            const char *src_path,
                                            char *out_path,
                                            uint32_t out_cap);

/* Read wall-clock epoch seconds using target clock_gettime (returns 0 on failure). */
uint32_t luminkit_focus_read_wall_sec(const struct luminkit_focus_hw_cfg *cfg);

/* Lifecycle & Super Island backend ops bound by target adapters. */
void luminkit_focus_backend_reset(void);
int32_t luminkit_focus_backend_attach(const struct luminkit_focus_hw_cfg *cfg,
                                      const struct canopus_context_v1 *ctx,
                                      int32_t island_id,
                                      const struct luminkit_island_desc_v1 *desc,
                                      const struct luminkit_island_ext_v1 *ext);
int32_t luminkit_focus_backend_refresh(const struct luminkit_focus_hw_cfg *cfg,
                                       const struct canopus_context_v1 *ctx,
                                       int32_t island_id,
                                       const struct luminkit_island_update_v1 *upd);
int32_t luminkit_focus_backend_detach(const struct luminkit_focus_hw_cfg *cfg,
                                      const struct canopus_context_v1 *ctx,
                                      int32_t island_id);

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_FOCUS_BACKEND_H */
