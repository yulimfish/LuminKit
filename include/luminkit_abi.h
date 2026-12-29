/*
 * luminkit_abi.h — Public binary ABI v1 for LuminKit.
 *
 * LuminKit is a headless Canopus ABI 2 capability provider module. Other
 * Canopus modules include this header (and optionally luminkit_client.h) to
 * discover LuminKit over ctx->bus and invoke Widget, Notification, Super
 * Island, and Control Center Quick Tile APIs.
 *
 * ABI stability rules:
 *  - Fixed-width integer types, natural ARM AAPCS alignment, no #pragma pack.
 *  - Append-only structs carrying struct_size; callers must zero-initialize
 *    and set struct_size = sizeof(*s).
 *  - All calls execute on the serialized Canopus module/UI owner task unless
 *    explicitly noted otherwise.
 */
#ifndef LUMINKIT_ABI_H
#define LUMINKIT_ABI_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------- */
/* Version & Magic                                                            */
/* -------------------------------------------------------------------------- */

#define LUMINKIT_ABI_MAJOR 1u
#define LUMINKIT_ABI_MINOR 5u

#define LUMINKIT_MAGIC_SERVICE       UINT32_C(0x314B4D4C) /* "LMK1" */
#define LUMINKIT_MAGIC_DISCOVER      UINT32_C(0x444B4D4C) /* "LMKD" */
#define LUMINKIT_MAGIC_READY         UINT32_C(0x524B4D4C) /* "LMKR" */
#define LUMINKIT_MAGIC_STOP          UINT32_C(0x534B4D4C) /* "LMKS" */
#define LUMINKIT_MAGIC_CMD           UINT32_C(0x434B4D4C) /* "LMKC" */
#define LUMINKIT_MAGIC_WIDGET_CANVAS UINT32_C(0x43574B4C) /* "LKWC" */
#define LUMINKIT_MAGIC_WIDGET_PATCH  UINT32_C(0x50574B4C) /* "LKWP" */

/* Canopus ctx->bus topics (each strictly < 32 bytes). */
#define LUMINKIT_BUS_TOPIC_DISCOVER "luminkit/discover"
#define LUMINKIT_BUS_TOPIC_CMD      "luminkit/cmd"
#define LUMINKIT_BUS_TOPIC_READY    "luminkit/ready"
#define LUMINKIT_BUS_TOPIC_STOPPING "luminkit/stopping"

/* QuickApp native Feature name (ADR-CAN-014: $app_require$("@app-module/luminkit")). */
#define LUMINKIT_QUICKAPP_FEATURE_NAME "luminkit"

/* -------------------------------------------------------------------------- */
/* Error Codes (0 or positive handle on success, negative on failure)         */
/* -------------------------------------------------------------------------- */

#define LUMINKIT_OK                  0
#define LUMINKIT_ERR_ARGUMENT        (-22) /* EINVAL */
#define LUMINKIT_ERR_UNSUPPORTED     (-38) /* ENOSYS: target lacks capability */
#define LUMINKIT_ERR_NOT_IMPLEMENTED (-39) /* domain backend not yet implemented */
#define LUMINKIT_ERR_DISABLED        (-13) /* EACCES: disabled in Manager config */
#define LUMINKIT_ERR_STATE           (-16) /* EBUSY / inactive or stale gen */
#define LUMINKIT_ERR_NOMEM           (-12) /* ENOMEM / slot table full */
#define LUMINKIT_ERR_NOTFOUND        (-2)  /* ENOENT */
#define LUMINKIT_ERR_EXIST           (-17) /* EEXIST */
#define LUMINKIT_ERR_IO              (-5)  /* EIO */
#define LUMINKIT_ERR_ABI_MISMATCH    (-71) /* EPROTO */
#define LUMINKIT_ERR_QUOTA           (-28) /* ENOSPC / quota exhausted */

/* -------------------------------------------------------------------------- */
/* Fixed Bounds                                                               */
/* -------------------------------------------------------------------------- */

#define LUMINKIT_OWNER_ID_MAX   48u
#define LUMINKIT_KEY_MAX        32u
#define LUMINKIT_TITLE_MAX      64u
#define LUMINKIT_SUBTITLE_MAX   64u
#define LUMINKIT_BODY_MAX       256u
#define LUMINKIT_PATH_MAX       128u
#define LUMINKIT_PAYLOAD_MAX    256u
#define LUMINKIT_TARGET_ID_MAX  48u
#define LUMINKIT_FAMILY_MAX     24u

#define LUMINKIT_MAX_WIDGETS           16u
#define LUMINKIT_MAX_ISLANDS           8u
#define LUMINKIT_MAX_TILES             16u
#define LUMINKIT_MAX_NOTIFS            16u
#define LUMINKIT_MAX_SCHED_JOBS        16u
#define LUMINKIT_WIDGET_MAX_NODES      16u
#define LUMINKIT_WIDGET_NODE_POOL_MAX  96u
#define LUMINKIT_WIDGET_NODE_TEXT_MAX  96u
#define LUMINKIT_WIDGET_MAX_DRAW_CMDS  16u
#define LUMINKIT_WIDGET_DRAW_POOL_MAX  96u

/* -------------------------------------------------------------------------- */
/* Capability & Backend Readiness Model                                       */
/* -------------------------------------------------------------------------- */

/* Capability gate & feature mask bits. */
#define LUMINKIT_CAP_WIDGET          (1u << 0)
#define LUMINKIT_CAP_NOTIFICATION    (1u << 1)
#define LUMINKIT_CAP_SUPER_ISLAND    (1u << 2)
#define LUMINKIT_CAP_QUICK_TILE      (1u << 3)
#define LUMINKIT_CAP_QUICKAPP_BRIDGE (1u << 4)
#define LUMINKIT_CAP_BUS_DISCOVERY   (1u << 5)

/* Honest backend readiness level reported per capability domain. */
enum luminkit_backend_state {
    LUMINKIT_BACKEND_UNSUPPORTED = 0u, /* target firmware cannot support this */
    LUMINKIT_BACKEND_STUB        = 1u, /* API/slot contract ready; firmware hook pending */
    LUMINKIT_BACKEND_BASELINE    = 2u, /* backed by standard Canopus service (e.g. ctx->notify) */
    LUMINKIT_BACKEND_NATIVE      = 3u, /* exact-target firmware injection implemented */
};

struct luminkit_capabilities_v1 {
    uint32_t struct_size;
    uint16_t abi_major;
    uint16_t abi_minor;
    uint32_t generation;
    char target_id[LUMINKIT_TARGET_ID_MAX];
    char device_family[LUMINKIT_FAMILY_MAX];
    uint32_t supported_mask;  /* LUMINKIT_CAP_* implemented/routable on target */
    uint32_t enabled_mask;    /* LUMINKIT_CAP_* currently enabled by Manager config */
    uint8_t widget_backend;   /* enum luminkit_backend_state */
    uint8_t notify_backend;   /* enum luminkit_backend_state */
    uint8_t island_backend;   /* enum luminkit_backend_state */
    uint8_t tile_backend;     /* enum luminkit_backend_state */
    uint8_t quickapp_backend; /* enum luminkit_backend_state */
    uint8_t reserved_pad[3];
    uint16_t widget_count;
    uint16_t widget_capacity;
    uint16_t island_count;
    uint16_t island_capacity;
    uint16_t tile_count;
    uint16_t tile_capacity;
    uint32_t notify_posted_total;
};

/* -------------------------------------------------------------------------- */
/* Domain 1: Widget (小组件)                                                  */
/* -------------------------------------------------------------------------- */

enum luminkit_widget_size {
    LUMINKIT_WIDGET_SIZE_COMPACT = 1u, /* 1x1 or narrow card */
    LUMINKIT_WIDGET_SIZE_MEDIUM  = 2u, /* 2x1 standard card */
    LUMINKIT_WIDGET_SIZE_LARGE   = 3u, /* full-screen / tall widget page */
};

enum luminkit_widget_layout {
    LUMINKIT_WIDGET_LAYOUT_CARD   = 1u,
    LUMINKIT_WIDGET_LAYOUT_METRIC = 2u,
    LUMINKIT_WIDGET_LAYOUT_LIST   = 3u,
    LUMINKIT_WIDGET_LAYOUT_CUSTOM = 4u,
};

#define LUMINKIT_WIDGET_FLAG_INTERACTIVE   (1u << 0)
#define LUMINKIT_WIDGET_FLAG_AUTO_REFRESH  (1u << 1)
#define LUMINKIT_WIDGET_FLAG_DRY_RUN       (1u << 2) /* register slot without invoking firmware UI hook */

#define LUMINKIT_WIDGET_ACTION_CLICK       0u
#define LUMINKIT_WIDGET_ACTION_LONG_PRESS  1u

typedef void (*luminkit_widget_action_cb_t)(int32_t widget_id,
                                            uint32_t action_code,
                                            void *user_data);

struct luminkit_widget_desc_v1 {
    uint32_t struct_size;
    const char *owner_id;     /* required, e.g. module_id or quickapp pkg */
    const char *widget_key;   /* required, unique per owner_id */
    const char *title;        /* required */
    const char *subtitle;     /* optional */
    const char *icon_path;    /* optional absolute LVGL image path */
    uint32_t size_class;      /* enum luminkit_widget_size */
    uint32_t layout_kind;     /* enum luminkit_widget_layout */
    uint32_t flags;           /* LUMINKIT_WIDGET_FLAG_* */
    uint32_t refresh_ms;      /* 0 = manual update */
    const void *payload;      /* optional UTF-8 JSON or layout payload */
    uint32_t payload_len;
    luminkit_widget_action_cb_t on_action;
    void *user_data;
};

struct luminkit_widget_update_v1 {
    uint32_t struct_size;
    const char *title;        /* NULL = keep existing */
    const char *subtitle;     /* NULL = keep existing */
    const char *icon_path;    /* NULL = keep existing */
    const void *payload;      /* NULL = keep existing */
    uint32_t payload_len;
    uint32_t flags;
};

/* --- Domain 1 Extension (ABI 1.3): Free-Form Declarative Widget Canvas --- */

#define LUMINKIT_WCOORD_AUTO     INT32_C(-32768)
#define LUMINKIT_WCOORD_PCT_FLAG INT32_C(0x40000000)
#define LUMINKIT_WCOORD_PCT(pct) \
    ((int32_t)(LUMINKIT_WCOORD_PCT_FLAG | ((int32_t)(pct) & 0x3FFF)))
#define LUMINKIT_WCOORD_IS_PCT(v) \
    ((((uint32_t)(v)) & UINT32_C(0xFFFF0000)) == UINT32_C(0x40000000))
#define LUMINKIT_WCOORD_PCT_VAL(v) ((int32_t)(((uint32_t)(v)) & 0x3FFFu))

enum luminkit_widget_align {
    LUMINKIT_WALIGN_TOP_LEFT     = 1u,
    LUMINKIT_WALIGN_TOP_MID      = 2u,
    LUMINKIT_WALIGN_TOP_RIGHT    = 3u,
    LUMINKIT_WALIGN_BOTTOM_LEFT  = 4u,
    LUMINKIT_WALIGN_BOTTOM_MID   = 5u,
    LUMINKIT_WALIGN_BOTTOM_RIGHT = 6u,
    LUMINKIT_WALIGN_LEFT_MID     = 7u,
    LUMINKIT_WALIGN_RIGHT_MID    = 8u,
    LUMINKIT_WALIGN_CENTER       = 9u,
};

enum luminkit_widget_container_layout {
    LUMINKIT_WLAYOUT_ABSOLUTE = 0u,
    LUMINKIT_WLAYOUT_COLUMN   = 1u,
    LUMINKIT_WLAYOUT_ROW      = 2u,
    LUMINKIT_WLAYOUT_GRID     = 3u,
};

enum luminkit_widget_cross_align {
    LUMINKIT_WCROSS_START  = 0u,
    LUMINKIT_WCROSS_CENTER = 1u,
    LUMINKIT_WCROSS_END    = 2u,
};

enum luminkit_widget_node_type {
    LUMINKIT_WNODE_BOX    = 1u,
    LUMINKIT_WNODE_LABEL  = 2u,
    LUMINKIT_WNODE_IMAGE  = 3u,
    LUMINKIT_WNODE_BAR    = 4u,
    LUMINKIT_WNODE_BUTTON = 5u,
    LUMINKIT_WNODE_DRAW   = 6u,
};

enum luminkit_widget_grad_dir {
    LUMINKIT_WGRAD_NONE       = 0u,
    LUMINKIT_WGRAD_VER        = 1u,
    LUMINKIT_WGRAD_HOR        = 2u,
    LUMINKIT_WGRAD_DIAG_TL_BR = 3u,
    LUMINKIT_WGRAD_DIAG_BL_TR = 4u,
};

enum luminkit_draw_op {
    LUMINKIT_DRAW_GRAD_RECT   = 1u,
    LUMINKIT_DRAW_RADIAL_GLOW = 2u,
    LUMINKIT_DRAW_LINE        = 3u,
    LUMINKIT_DRAW_POLYLINE    = 4u,
    LUMINKIT_DRAW_ARC         = 5u,
    LUMINKIT_DRAW_BARS        = 6u,
    LUMINKIT_DRAW_CIRCLE      = 7u,
};

#define LUMINKIT_DRAW_FLAG_AREA_FILL     (1u << 0)
#define LUMINKIT_DRAW_FLAG_DOTS          (1u << 1)
#define LUMINKIT_DRAW_FLAG_ROUND_CAP     (1u << 2)
#define LUMINKIT_DRAW_FLAG_BAR_RANGE     (1u << 3)
#define LUMINKIT_DRAW_FLAG_STAGE_PALETTE (1u << 4)
#define LUMINKIT_DRAW_FLAG_NORM_1000     (1u << 5) /* pts x,y in 0..1000 scaled to draw node w,h */

struct luminkit_draw_cmd_v1 {
    uint8_t op;          /* enum luminkit_draw_op */
    uint8_t flags;       /* LUMINKIT_DRAW_FLAG_* */
    uint8_t stroke_width;
    uint8_t radius;
    uint8_t opa0;        /* 0 => 255 for LINE/ARC/POLYLINE/BARS/CIRCLE, explicit 0..255 via param if needed */
    uint8_t opa1;        /* 0 => inherit opa0 (or 0 for GLOW outer edge when GLOW_FADE set) */
    uint8_t count;       /* POLYLINE points (2..8) or BARS count (1..8) */
    uint8_t param;       /* GRAD_RECT dir / ARC track opa / BARS gap px / GLOW edge alpha */
    uint32_t color0;     /* primary 0x00RRGGBB */
    uint32_t color1;     /* secondary/gradient end 0x00RRGGBB */
    uint32_t color2;     /* track/area fill 0x00RRGGBB */
    int16_t pts[16];     /* op-specific coordinates / values */
};

enum luminkit_widget_font_size {
    LUMINKIT_WFONT_SMALL  = 0u, /* 24px */
    LUMINKIT_WFONT_MEDIUM = 1u, /* 28px */
    LUMINKIT_WFONT_LARGE  = 2u, /* 32px on p67 / 28px on q66 */
};

enum luminkit_widget_text_align {
    LUMINKIT_WTALIGN_DEFAULT = 0u,
    LUMINKIT_WTALIGN_LEFT    = 1u,
    LUMINKIT_WTALIGN_CENTER  = 2u,
    LUMINKIT_WTALIGN_RIGHT   = 3u,
};

#define LUMINKIT_WCANVAS_FLAG_INLINE    (1u << 0)
#define LUMINKIT_WCANVAS_FLAG_NO_CLIP   (1u << 1)
#define LUMINKIT_WCANVAS_FLAG_FULL_PAGE (1u << 2)

#define LUMINKIT_WNODE_FLAG_HIDDEN      (1u << 0)
#define LUMINKIT_WNODE_FLAG_CLICKABLE   (1u << 1)
#define LUMINKIT_WNODE_FLAG_CLIP_CORNER (1u << 2)

#define LUMINKIT_WPATCH_TEXT      (1u << 0)
#define LUMINKIT_WPATCH_BAR_VALUE (1u << 1)
#define LUMINKIT_WPATCH_BAR_RANGE (1u << 2)
#define LUMINKIT_WPATCH_BG_COLOR  (1u << 3)
#define LUMINKIT_WPATCH_FG_COLOR  (1u << 4)
#define LUMINKIT_WPATCH_BORDER    (1u << 5)
#define LUMINKIT_WPATCH_OPA       (1u << 6)
#define LUMINKIT_WPATCH_HIDDEN    (1u << 7)
#define LUMINKIT_WPATCH_GEOMETRY  (1u << 8)
#define LUMINKIT_WPATCH_SCALE     (1u << 9)

struct luminkit_widget_node_v1 {
    uint16_t node_id;           /* creator-chosen non-zero ID for patching */
    uint8_t type;               /* enum luminkit_widget_node_type */
    int8_t parent_index;        /* -1 = card root, >= 0 = index of ancestor BOX */
    uint8_t align;              /* enum luminkit_widget_align (0 => TOP_LEFT) */
    uint8_t layout_mode;        /* BOX only: enum luminkit_widget_container_layout */
    uint8_t cross_align;        /* BOX only: enum luminkit_widget_cross_align */
    uint8_t grid_cols;          /* BOX GRID only (1..6) */
    int32_t x;
    int32_t y;
    int32_t w;                  /* px, LUMINKIT_WCOORD_PCT, or LUMINKIT_WCOORD_AUTO */
    int32_t h;                  /* px, LUMINKIT_WCOORD_PCT, or LUMINKIT_WCOORD_AUTO */
    uint8_t pad_top;
    uint8_t pad_bottom;
    uint8_t pad_left;
    uint8_t pad_right;
    uint8_t gap;
    uint8_t row_gap;
    uint8_t radius;
    uint8_t border_width;
    uint8_t bg_opa;
    uint8_t fg_opa;
    uint8_t border_opa;
    uint8_t opa;                /* 0 => 255 (opaque) unless explicitly 1..255 */
    uint32_t bg_color;          /* 0x00RRGGBB */
    uint32_t fg_color;          /* label text color / bar indicator color */
    uint32_t border_color;
    uint8_t font_size;          /* enum luminkit_widget_font_size */
    uint8_t text_align;         /* enum luminkit_widget_text_align */
    uint16_t flags;             /* LUMINKIT_WNODE_FLAG_* */
    uint16_t click_action;      /* action_code on tap (0 => LUMINKIT_WIDGET_ACTION_CLICK) */
    uint16_t long_press_action; /* action_code on long press (0 => LUMINKIT_WIDGET_ACTION_LONG_PRESS) */
    uint16_t scale_x;           /* IMAGE: 256 = 1.0x (0 => 256) */
    uint16_t scale_y;           /* IMAGE: 256 = 1.0x (0 => 256) */
    int32_t value_min;          /* BAR min */
    int32_t value_max;          /* BAR max (0 => 100 when min==0) */
    int32_t value_cur;          /* BAR current value */
    char text[LUMINKIT_WIDGET_NODE_TEXT_MAX]; /* LABEL/BUTTON UTF-8 or IMAGE path */
    /* Added in ABI 1.4: native gradients & 2D vector draw slice */
    uint32_t bg_grad_color;     /* 0x00RRGGBB */
    uint8_t bg_grad_dir;        /* enum luminkit_widget_grad_dir */
    uint8_t bg_main_stop;       /* 0..255 */
    uint8_t bg_grad_stop;       /* 0..255 (0 => 255) */
    uint8_t reserved_grad;
    uint16_t draw_start;        /* DRAW: start index in canvas->draw_cmds */
    uint16_t draw_count;        /* DRAW: number of commands */
};

struct luminkit_widget_canvas_v1 {
    uint32_t magic;        /* LUMINKIT_MAGIC_WIDGET_CANVAS */
    uint32_t struct_size;  /* sizeof(struct luminkit_widget_canvas_v1) */
    int32_t width;         /* px, PCT of deck_width, or 0/AUTO for full deck */
    int32_t height;        /* px or 0/AUTO for default height */
    uint32_t flags;        /* LUMINKIT_WCANVAS_FLAG_* */
    uint32_t bg_color;
    uint32_t border_color;
    uint8_t bg_opa;
    uint8_t border_opa;
    uint8_t border_width;
    uint8_t radius;
    uint8_t pad_top;
    uint8_t pad_bottom;
    uint8_t pad_left;
    uint8_t pad_right;
    uint8_t layout_mode;   /* enum luminkit_widget_container_layout */
    uint8_t cross_align;   /* enum luminkit_widget_cross_align */
    uint8_t gap;
    uint8_t row_gap;
    uint8_t grid_cols;
    uint8_t margin_bottom;
    uint8_t bg_grad_dir;   /* ABI 1.4: enum luminkit_widget_grad_dir */
    uint8_t bg_main_stop;  /* ABI 1.4: 0..255 */
    uint32_t node_count;
    const struct luminkit_widget_node_v1 *nodes;
    /* Added in ABI 1.4: card gradient & vector draw list */
    uint32_t bg_grad_color;
    uint8_t bg_grad_stop;  /* 0 => 255 */
    uint8_t reserved_v14[3];
    uint32_t draw_cmd_count;
    const struct luminkit_draw_cmd_v1 *draw_cmds;
};

struct luminkit_widget_node_patch_v1 {
    uint16_t node_id;
    uint16_t hidden_val;   /* 1 = hide, 0 = show (when LUMINKIT_WPATCH_HIDDEN) */
    uint32_t mask;         /* LUMINKIT_WPATCH_* */
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
    uint8_t align;
    uint8_t border_width;
    uint8_t bg_opa;
    uint8_t fg_opa;
    uint8_t border_opa;
    uint8_t opa;
    uint8_t reserved[2];
    uint32_t bg_color;
    uint32_t fg_color;
    uint32_t border_color;
    uint16_t scale_x;
    uint16_t scale_y;
    int32_t value_min;
    int32_t value_max;
    int32_t value_cur;
    char text[LUMINKIT_WIDGET_NODE_TEXT_MAX];
};

struct luminkit_widget_patch_v1 {
    uint32_t magic;       /* LUMINKIT_MAGIC_WIDGET_PATCH */
    uint32_t struct_size; /* sizeof(struct luminkit_widget_patch_v1) */
    uint32_t patch_count;
    const struct luminkit_widget_node_patch_v1 *patches;
};

#define LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET (1u << 0)

struct luminkit_widget_metrics_v1 {
    uint32_t struct_size;
    uint16_t screen_width;
    uint16_t screen_height;
    uint16_t deck_width;
    uint16_t default_card_radius;
    uint16_t max_nodes_per_widget;
    uint16_t node_pool_free;
    uint16_t node_pool_capacity;
    uint16_t flags;
};

/* -------------------------------------------------------------------------- */
/* Domain 2: Notification (通知)                                              */
/* -------------------------------------------------------------------------- */

enum luminkit_notify_priority {
    LUMINKIT_NOTIFY_PRIORITY_LOW     = 0u,
    LUMINKIT_NOTIFY_PRIORITY_DEFAULT = 1u,
    LUMINKIT_NOTIFY_PRIORITY_HIGH    = 2u,
    LUMINKIT_NOTIFY_PRIORITY_URGENT  = 3u,
};

#define LUMINKIT_NOTIFY_FLAG_VIBRATE       (1u << 0)
#define LUMINKIT_NOTIFY_FLAG_SILENT        (1u << 1)
#define LUMINKIT_NOTIFY_FLAG_ONGOING       (1u << 2)
#define LUMINKIT_NOTIFY_FLAG_REPLACE_TAG   (1u << 3)
#define LUMINKIT_NOTIFY_FLAG_DRY_RUN       (1u << 4)

typedef void (*luminkit_notify_action_cb_t)(int32_t notify_id,
                                            uint32_t action_code,
                                            void *user_data);

struct luminkit_notification_req_v1 {
    uint32_t struct_size;
    const char *owner_id;     /* required */
    const char *tag;          /* optional dedup/update key */
    const char *title;        /* required */
    const char *body;         /* required */
    const char *icon_path;    /* optional absolute LVGL image path */
    uint32_t priority;        /* enum luminkit_notify_priority */
    uint32_t flags;           /* LUMINKIT_NOTIFY_FLAG_* */
    const char *action_label; /* optional */
    luminkit_notify_action_cb_t on_action;
    void *user_data;
};

struct luminkit_notification_quota_v1 {
    uint32_t struct_size;
    uint32_t posted_total;
    uint32_t active_tracked;
    uint32_t max_tracked;
    uint8_t backend_state;    /* enum luminkit_backend_state */
    uint8_t reserved[3];
};

/* -------------------------------------------------------------------------- */
/* Domain 3: Super Island Notification (超级岛通知)                            */
/* -------------------------------------------------------------------------- */

enum luminkit_island_template {
    LUMINKIT_ISLAND_TPL_PILL       = 1u,
    LUMINKIT_ISLAND_TPL_PROGRESS   = 2u,
    LUMINKIT_ISLAND_TPL_TIMER      = 3u,
    LUMINKIT_ISLAND_TPL_MEDIA      = 4u,
    LUMINKIT_ISLAND_TPL_NAVIGATION = 5u,
    LUMINKIT_ISLAND_TPL_CUSTOM     = 6u,
};

enum luminkit_island_event {
    LUMINKIT_ISLAND_EVT_TAP     = 1u,
    LUMINKIT_ISLAND_EVT_EXPAND  = 2u,
    LUMINKIT_ISLAND_EVT_DISMISS = 3u,
    LUMINKIT_ISLAND_EVT_ACTION  = 4u,
};

#define LUMINKIT_ISLAND_FLAG_EXPANDABLE   (1u << 0)
#define LUMINKIT_ISLAND_FLAG_PINNED       (1u << 1)
#define LUMINKIT_ISLAND_FLAG_AUTO_DISMISS (1u << 2)
#define LUMINKIT_ISLAND_FLAG_DRY_RUN      (1u << 3)
#define LUMINKIT_ISLAND_FLAG_VIBRATE      (1u << 4) /* ABI 1.4: trigger haptic alert on publish */

typedef void (*luminkit_island_event_cb_t)(int32_t island_id,
                                           uint32_t event_kind,
                                           void *user_data);

struct luminkit_island_desc_v1 {
    uint32_t struct_size;
    const char *owner_id;     /* required */
    const char *island_key;   /* required, unique per owner_id */
    const char *title;        /* required */
    const char *subtitle;     /* optional */
    const char *short_text;   /* optional compact pill text */
    const char *icon_path;    /* optional absolute image path */
    uint32_t template_kind;   /* enum luminkit_island_template */
    uint32_t accent_rgb;      /* 0x00RRGGBB */
    uint32_t progress_permille; /* 0..1000 */
    uint32_t ttl_ms;          /* 0 = persistent until dismissed */
    uint32_t priority;
    uint32_t flags;           /* LUMINKIT_ISLAND_FLAG_* */
    luminkit_island_event_cb_t on_event;
    void *user_data;
};

struct luminkit_island_update_v1 {
    uint32_t struct_size;
    const char *title;
    const char *subtitle;
    const char *short_text;
    const char *icon_path;
    uint32_t accent_rgb;
    uint32_t progress_permille;
    uint32_t update_mask;     /* bit0:accent, bit1:progress, bit2:ttl */
    uint32_t ttl_ms;
};

#define LUMINKIT_ISLAND_UPD_ACCENT   (1u << 0)
#define LUMINKIT_ISLAND_UPD_PROGRESS (1u << 1)
#define LUMINKIT_ISLAND_UPD_TTL      (1u << 2)

/* Added in ABI 1.4: optional extended Focus V2 metadata & dynamic small icon. */
struct luminkit_island_ext_v1 {
    uint32_t struct_size;
    const char *app_name;        /* optional display name for focus notification */
    const char *hint_label;      /* optional 3-zone card hint small label */
    const char *hint_value;      /* optional 3-zone card hint highlighted value */
    const char *small_icon_path; /* optional 48x48 LVGL .bin path */
};

/* Added in ABI 1.4: optional exact-timestamp scheduled notification/focus job.
 * Zero business policy: fires the exact requested kind at trigger_epoch_sec. */
enum luminkit_sched_kind {
    LUMINKIT_SCHED_KIND_NOTIFY = 1u,
    LUMINKIT_SCHED_KIND_ISLAND = 2u,
};

struct luminkit_sched_job_v1 {
    uint32_t struct_size;
    const char *owner_id;        /* required */
    const char *job_key;         /* required, unique per owner_id */
    uint32_t kind;               /* enum luminkit_sched_kind */
    uint32_t trigger_epoch_sec;  /* exact UTC Unix seconds (0 = fire immediately) */
    const char *title;           /* required */
    const char *body;            /* body (notify) or subtitle (island) */
    const char *short_text;      /* optional island ticker text */
    const char *app_name;        /* optional island app display name */
    const char *hint_label;      /* optional island hint label */
    const char *hint_value;      /* optional island hint value */
    const char *icon_path;       /* optional large/normal icon .bin path */
    const char *small_icon_path; /* optional small 48x48 island icon .bin path */
    uint32_t accent_rgb;         /* 0x00RRGGBB (island) */
    uint32_t priority;           /* priority (notify/island) */
    uint32_t flags;              /* LUMINKIT_NOTIFY_FLAG_* or LUMINKIT_ISLAND_FLAG_* */
};

/* -------------------------------------------------------------------------- */
/* Domain 4: Control Center Quick Tile (控制中心快捷按钮)                      */
/* -------------------------------------------------------------------------- */

enum luminkit_tile_kind {
    LUMINKIT_TILE_KIND_TOGGLE = 1u,
    LUMINKIT_TILE_KIND_ACTION = 2u,
    LUMINKIT_TILE_KIND_CYCLE  = 3u,
    LUMINKIT_TILE_KIND_STATUS = 4u,
};

enum luminkit_tile_state {
    LUMINKIT_TILE_STATE_INACTIVE    = 0u,
    LUMINKIT_TILE_STATE_ACTIVE      = 1u,
    LUMINKIT_TILE_STATE_BUSY        = 2u,
    LUMINKIT_TILE_STATE_UNAVAILABLE = 3u,
};

#define LUMINKIT_TILE_FLAG_LONG_PRESS (1u << 0)
#define LUMINKIT_TILE_FLAG_DRY_RUN    (1u << 1)

typedef void (*luminkit_tile_click_cb_t)(int32_t tile_id,
                                         uint32_t current_state,
                                         void *user_data);

struct luminkit_tile_desc_v1 {
    uint32_t struct_size;
    const char *owner_id;           /* required */
    const char *tile_key;           /* required, unique per owner_id */
    const char *label;              /* required */
    const char *subtitle;           /* optional */
    const char *icon_active_path;   /* optional */
    const char *icon_inactive_path; /* optional */
    uint32_t tile_kind;             /* enum luminkit_tile_kind */
    uint32_t initial_state;         /* enum luminkit_tile_state */
    uint32_t flags;                 /* LUMINKIT_TILE_FLAG_* */
    luminkit_tile_click_cb_t on_click;
    luminkit_tile_click_cb_t on_long_press;
    void *user_data;
};

struct luminkit_tile_update_v1 {
    uint32_t struct_size;
    const char *label;
    const char *subtitle;
    const char *icon_active_path;
    const char *icon_inactive_path;
    uint32_t state;
    uint32_t has_state;
};

/* -------------------------------------------------------------------------- */
/* Direct Service VTable (discovered via ctx->bus "luminkit/discover")        */
/* -------------------------------------------------------------------------- */

struct luminkit_service_v1 {
    uint32_t magic;       /* LUMINKIT_MAGIC_SERVICE */
    uint32_t struct_size; /* sizeof(struct luminkit_service_v1) */
    uint16_t abi_major;
    uint16_t abi_minor;
    uint32_t generation;

    /* Capability introspection */
    int32_t (*query_caps)(uint32_t expected_gen,
                          struct luminkit_capabilities_v1 *out_caps);

    /* Domain 1: Widgets */
    int32_t (*widget_register)(uint32_t expected_gen,
                               const struct luminkit_widget_desc_v1 *desc);
    int32_t (*widget_update)(uint32_t expected_gen,
                             int32_t widget_id,
                             const struct luminkit_widget_update_v1 *upd);
    int32_t (*widget_unregister)(uint32_t expected_gen, int32_t widget_id);

    /* Domain 2: Notifications */
    int32_t (*notify_post)(uint32_t expected_gen,
                           const struct luminkit_notification_req_v1 *req);
    int32_t (*notify_cancel)(uint32_t expected_gen, int32_t notify_id);
    int32_t (*notify_query_quota)(uint32_t expected_gen,
                                  struct luminkit_notification_quota_v1 *out_quota);

    /* Domain 3: Super Island */
    int32_t (*island_publish)(uint32_t expected_gen,
                              const struct luminkit_island_desc_v1 *desc);
    int32_t (*island_update)(uint32_t expected_gen,
                             int32_t island_id,
                             const struct luminkit_island_update_v1 *upd);
    int32_t (*island_dismiss)(uint32_t expected_gen, int32_t island_id);

    /* Domain 4: Control Center Quick Tiles */
    int32_t (*tile_register)(uint32_t expected_gen,
                             const struct luminkit_tile_desc_v1 *desc);
    int32_t (*tile_update)(uint32_t expected_gen,
                           int32_t tile_id,
                           const struct luminkit_tile_update_v1 *upd);
    int32_t (*tile_set_state)(uint32_t expected_gen,
                              int32_t tile_id,
                              uint32_t new_state);
    int32_t (*tile_unregister)(uint32_t expected_gen, int32_t tile_id);

    /* Bulk cleanup helper for consumer module deactivation */
    int32_t (*unregister_owner)(uint32_t expected_gen, const char *owner_id);

    /* Added in ABI 1.2: open a firmware or Canopus module app page (e.g. from
     * a Quick Tile on_click or on_long_press callback). */
    int32_t (*open_page)(uint32_t expected_gen,
                         uint32_t app_id,
                         uint32_t page_id);

    /* Added in ABI 1.3: free-form declarative widget canvas, partial patching,
     * and runtime display/pool metrics. */
    int32_t (*widget_set_canvas)(uint32_t expected_gen,
                                 int32_t widget_id,
                                 const struct luminkit_widget_canvas_v1 *canvas);
    int32_t (*widget_patch_nodes)(uint32_t expected_gen,
                                  int32_t widget_id,
                                  const struct luminkit_widget_patch_v1 *patch);
    int32_t (*widget_query_metrics)(uint32_t expected_gen,
                                    struct luminkit_widget_metrics_v1 *out_metrics);

    /* Added in ABI 1.4: extended Focus V2 metadata & exact-timestamp scheduler. */
    int32_t (*island_publish_ext)(uint32_t expected_gen,
                                  const struct luminkit_island_desc_v1 *desc,
                                  const struct luminkit_island_ext_v1 *ext);
    int32_t (*sched_upsert)(uint32_t expected_gen,
                            const struct luminkit_sched_job_v1 *job);
    int32_t (*sched_cancel)(uint32_t expected_gen,
                            const char *owner_id,
                            const char *job_key);
    int32_t (*sched_clear_owner)(uint32_t expected_gen,
                                 const char *owner_id);
};

struct luminkit_page_req_v1 {
    uint32_t struct_size;
    uint32_t app_id;  /* 16-bit firmware or Canopus launcher app ID */
    uint32_t page_id; /* 16-bit page ID (0 for root page) */
};

/* -------------------------------------------------------------------------- */
/* Bus Discovery, Lifecycle Events & Command Envelope                         */
/* -------------------------------------------------------------------------- */

struct luminkit_discover_reply_v1 {
    uint32_t struct_size;
    int32_t status;
    uint32_t generation;
    const struct luminkit_service_v1 *service;
};

/* Published on LUMINKIT_BUS_TOPIC_DISCOVER by consumer modules.
 * Payload is const per ctx->bus contract; LuminKit writes only to *reply. */
struct luminkit_discover_req_v1 {
    uint32_t magic;       /* LUMINKIT_MAGIC_DISCOVER */
    uint32_t struct_size; /* sizeof(struct luminkit_discover_req_v1) */
    uint16_t abi_major;
    uint16_t abi_minor;
    struct luminkit_discover_reply_v1 *reply;
};

/* Published by LuminKit on LUMINKIT_BUS_TOPIC_READY after activation.
 * Consumers receiving this event MUST NOT call ctx->bus->publish inside the
 * callback (Canopus bus forbids recursive publish); bind service directly. */
struct luminkit_ready_event_v1 {
    uint32_t magic;       /* LUMINKIT_MAGIC_READY */
    uint32_t struct_size;
    uint16_t abi_major;
    uint16_t abi_minor;
    uint32_t generation;
    const struct luminkit_service_v1 *service;
};

/* Published by LuminKit on LUMINKIT_BUS_TOPIC_STOPPING during teardown. */
struct luminkit_stop_event_v1 {
    uint32_t magic;       /* LUMINKIT_MAGIC_STOP */
    uint32_t struct_size;
    uint32_t generation;
};

/* Optional command-envelope dispatch over LUMINKIT_BUS_TOPIC_CMD for callers
 * that prefer message-oriented invocation over caching the C vtable. */
enum luminkit_cmd_op {
    LUMINKIT_CMD_QUERY_CAPS         = 1u,
    LUMINKIT_CMD_WIDGET_REG         = 2u,
    LUMINKIT_CMD_WIDGET_UNREG       = 3u,
    LUMINKIT_CMD_NOTIFY_POST        = 4u,
    LUMINKIT_CMD_ISLAND_PUBLISH     = 5u,
    LUMINKIT_CMD_ISLAND_DISMISS     = 6u,
    LUMINKIT_CMD_TILE_REG           = 7u,
    LUMINKIT_CMD_TILE_SET_STATE     = 8u,
    LUMINKIT_CMD_TILE_UNREG         = 9u,
    LUMINKIT_CMD_UNREG_OWNER        = 10u,
    /* Added in ABI 1.1 */
    LUMINKIT_CMD_WIDGET_UPDATE      = 11u,
    LUMINKIT_CMD_NOTIFY_CANCEL      = 12u,
    LUMINKIT_CMD_NOTIFY_QUERY_QUOTA = 13u,
    LUMINKIT_CMD_ISLAND_UPDATE      = 14u,
    LUMINKIT_CMD_TILE_UPDATE        = 15u,
    /* Added in ABI 1.2 */
    LUMINKIT_CMD_OPEN_PAGE          = 16u,
    /* Added in ABI 1.3 */
    LUMINKIT_CMD_WIDGET_SET_CANVAS  = 17u,
    LUMINKIT_CMD_WIDGET_PATCH_NODES = 18u,
    LUMINKIT_CMD_WIDGET_METRICS     = 19u,
    /* Added in ABI 1.4 */
    LUMINKIT_CMD_ISLAND_PUBLISH_EXT = 20u,
    LUMINKIT_CMD_SCHED_UPSERT       = 21u,
    LUMINKIT_CMD_SCHED_CANCEL       = 22u,
    LUMINKIT_CMD_SCHED_CLEAR_OWNER  = 23u,
};

struct luminkit_island_ext_req_v1 {
    uint32_t struct_size;
    const struct luminkit_island_desc_v1 *desc;
    const struct luminkit_island_ext_v1 *ext;
};

struct luminkit_sched_cancel_req_v1 {
    uint32_t struct_size;
    const char *owner_id;
    const char *job_key;
};

struct luminkit_cmd_reply_v1 {
    uint32_t struct_size;
    int32_t result; /* LUMINKIT_OK, positive handle id, or negative error */
};

struct luminkit_cmd_msg_v1 {
    uint32_t magic;       /* LUMINKIT_MAGIC_CMD */
    uint32_t struct_size;
    uint16_t abi_major;
    uint16_t abi_minor;
    uint32_t op;          /* enum luminkit_cmd_op */
    int32_t handle_id;    /* for update/unregister/dismiss/set_state */
    uint32_t arg_u32;     /* e.g. new tile state */
    const void *in_data;  /* op-specific input struct pointer or owner_id */
    void *out_data;       /* op-specific output struct pointer (e.g. caps) */
    struct luminkit_cmd_reply_v1 *reply;
};

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_ABI_H */
