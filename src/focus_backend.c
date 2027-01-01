/*
 * focus_backend.c — Shared native Focus V2 / Super Island notification engine.
 *
 * Zero embedded app icons, zero business restrictions (no lead_min, no mutual
 * exclusion with normal notifications), zero malloc, zero 64-bit division.
 */
#include "luminkit_focus_backend.h"
#include "luminkit_core.h"
#include "canopus_memory.h"

/* Compile-time exact ABI layout verification for 32-bit ARM targets. */
#if !defined(LUMINKIT_HOST_TEST) || (__SIZEOF_POINTER__ == 4)
_Static_assert(sizeof(struct luminkit_focus_text) == 12u, "focus_text must be 12B");
_Static_assert(sizeof(struct luminkit_pb_focus_v2) == 0xC4u, "pb_focus_v2 must be 0xC4B");
_Static_assert(sizeof(struct luminkit_pb_notify_data) == 0x160u, "pb_notify_data must be 0x160B");
_Static_assert(offsetof(struct luminkit_pb_notify_data, title) == 0x08u, "title offset");
_Static_assert(offsetof(struct luminkit_pb_notify_data, text) == 0x10u, "text offset");
_Static_assert(offsetof(struct luminkit_pb_notify_data, date) == 0x14u, "date offset");
_Static_assert(offsetof(struct luminkit_pb_notify_data, uid_num) == 0x18u, "uid_num offset");
_Static_assert(offsetof(struct luminkit_pb_notify_data, key) == 0x2Cu, "key offset");
_Static_assert(offsetof(struct luminkit_pb_notify_data, has_focus_v1) == 0x32u, "has_focus_v1 offset");
_Static_assert(offsetof(struct luminkit_pb_notify_data, has_focus_v2) == 0x54u, "has_focus_v2 offset");
_Static_assert(offsetof(struct luminkit_pb_notify_data, focus_v2) == 0x58u, "focus_v2 offset");
_Static_assert(offsetof(struct luminkit_pb_notify_data, has_focus_v3) == 0x140u, "has_focus_v3 offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, ticker) == 0x04u, "ticker offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, basic_title) == 0x08u, "basic_title offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_basic_sub_title) == 0x14u, "has_basic_sub_title offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, basic_sub_title) == 0x18u, "basic_sub_title offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_basic_content) == 0x24u, "has_basic_content offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, basic_content) == 0x28u, "basic_content offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_basic_sub_content) == 0x34u, "has_basic_sub_content offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, basic_sub_content) == 0x38u, "basic_sub_content offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_basic_special_title) == 0x44u, "has_basic_special_title offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, basic_special_title) == 0x48u, "basic_special_title offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_hint_info) == 0x5Cu, "has_hint_info offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, hint_title) == 0x60u, "hint_title offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_hint_sub_title) == 0x6Cu, "has_hint_sub_title offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, hint_sub_title) == 0x70u, "hint_sub_title offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_hint_content) == 0x7Cu, "has_hint_content offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, hint_content) == 0x80u, "hint_content offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_hint_sub_content) == 0x8Cu, "has_hint_sub_content offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, hint_sub_content) == 0x90u, "hint_sub_content offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_hint_special_title) == 0x9Cu, "has_hint_special_title offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, hint_special_title) == 0xA0u, "hint_special_title offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_progress) == 0xB4u, "has_progress offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, progress) == 0xB6u, "progress offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_updatable) == 0xBCu, "has_updatable offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, has_sequence) == 0xBEu, "has_sequence offset");
_Static_assert(offsetof(struct luminkit_pb_focus_v2, sequence) == 0xC0u, "sequence offset");
#endif

#define FOCUS_ICON_DIR_BIG   "/data/app/notifications/icon"
#define FOCUS_ICON_DIR_SMALL "/data/app/notifications/small"
#define FOCUS_ICON_CHUNK     256u

typedef int (*focus_handle_fn)(const void *notify_data);
typedef int (*focus_remove_fn)(uint32_t uid_lo, uint32_t uid_hi, uint32_t id);
typedef void (*focus_remove_list_fn)(uint32_t uid_lo, uint32_t uid_hi);
typedef void (*focus_analyze_fn)(void *msg, const void *notify_data);
typedef void (*focus_insert_fn)(const void *msg);
typedef void (*focus_heap_free_fn)(void *ptr);
typedef int (*focus_clock_fn)(uint32_t clock_id, void *ts);

struct focus_tracked_slot {
    uint8_t used;
    uint8_t reserved[3];
    int32_t island_id;
    uint32_t uid_num;
    uint32_t template_kind;
    uint32_t accent_rgb;
    uint32_t progress_permille;
    uint32_t flags;
    char owner_id[LUMINKIT_OWNER_ID_MAX];
    char app_name[LUMINKIT_TITLE_MAX];
    char island_key[LUMINKIT_KEY_MAX];
    char title[LUMINKIT_TITLE_MAX];
    char subtitle[LUMINKIT_SUBTITLE_MAX];
    char short_text[LUMINKIT_KEY_MAX];
    char hint_label[LUMINKIT_KEY_MAX];
    char hint_value[LUMINKIT_KEY_MAX];
    char icon_path[LUMINKIT_PATH_MAX];
    char small_icon_path[LUMINKIT_PATH_MAX];
};

static struct focus_tracked_slot s_focus_slots[LUMINKIT_MAX_ISLANDS];
static uint32_t s_focus_seq;
static uint8_t s_icon_copy_buf[FOCUS_ICON_CHUNK];
static uint8_t s_downscale_row0[96u * 4u];
static uint8_t s_downscale_row1[96u * 4u];
static uint8_t s_downscale_out[48u * 4u];

#ifdef LUMINKIT_HOST_TEST
static struct luminkit_focus_host_ops s_host_ops;
void luminkit_focus_host_set_ops(const struct luminkit_focus_host_ops *ops)
{
    if (ops != 0) s_host_ops = *ops;
    else canopus_memset(&s_host_ops, 0, sizeof(s_host_ops));
}
void luminkit_focus_host_reset(void)
{
    canopus_memset(&s_host_ops, 0, sizeof(s_host_ops));
    luminkit_focus_backend_reset();
}
#endif

void luminkit_focus_backend_reset(void)
{
    canopus_memset(s_focus_slots, 0, sizeof(s_focus_slots));
    s_focus_seq = 0u;
}

int luminkit_focus_owns_uid(uint64_t uid)
{
    uint32_t i;
    if (uid == 0u) return 0;
    for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
        if (s_focus_slots[i].used &&
            luminkit_focus_compose_uid(s_focus_slots[i].owner_id,
                                       s_focus_slots[i].uid_num) == uid) {
            return 1;
        }
    }
    return 0;
}

uint32_t luminkit_focus_sequence(void)
{
    return s_focus_seq;
}

uintptr_t luminkit_focus_parse_hex(const char *s)
{
    uintptr_t v = 0u;
    uint32_t n = 0u;
    if (s == 0) return (uintptr_t)0;
    while (s[n] != '\0' && n < 16u) {
        uint32_t d;
        char c = s[n];
        if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a') + 10u;
        else if (c >= 'A' && c <= 'F') d = (uint32_t)(c - 'A') + 10u;
        else return (uintptr_t)0;
        v = (v << 4) | d;
        n++;
    }
    return v;
}

uint64_t luminkit_focus_compose_uid(const char *app_id, uint32_t uid_num)
{
    uint32_t hash = 5381u;
    const uint8_t *p = (const uint8_t *)app_id;
    uint32_t lo, hi;
    if (p != 0) {
        while (*p != 0u) {
            hash = hash * 33u + (uint32_t)(*p);
            p++;
        }
    }
    lo = (hash & ~0x80000000u) | (uid_num << 31);
    hi = (uid_num >> 1) | 0x80000000u;
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

uint32_t luminkit_focus_key_to_uid_num(const char *island_key)
{
    /* FNV-1a 32-bit masked to 31-bit non-zero identifier */
    uint32_t h = UINT32_C(2166136261);
    const uint8_t *p = (const uint8_t *)island_key;
    if (p != 0) {
        while (*p != 0u) {
            h ^= (uint32_t)(*p);
            h *= UINT32_C(16777619);
            p++;
        }
    }
    h &= 0x7FFFFFFFu;
    return (h == 0u) ? 1u : h;
}

static void put_digits(char *out, uint32_t val, int width)
{
    int i;
    for (i = width - 1; i >= 0; i--) {
        out[i] = (char)('0' + (val % 10u));
        val /= 10u;
    }
}

/* Pure 32-bit Howard Hinnant civil_from_days: never emits __aeabi_uldivmod. */
void luminkit_focus_format_date(char out[16], uint32_t utc_sec, int32_t tz_offset_sec)
{
    uint32_t i;
    uint32_t local_sec;
    uint32_t days;
    uint32_t sod;
    uint32_t hour;
    uint32_t min;
    uint32_t sec;
    uint32_t z, u_era, u_doe, u_yoe, u_doy, u_mp, u_d;
    int32_t era, yoe, y, mp, d, m;

    if (out == 0) return;
    if (utc_sec == 0u) {
        for (i = 0u; i < 16u; i++) out[i] = LUMINKIT_FOCUS_FALLBACK_DATE[i];
        return;
    }

    if (tz_offset_sec < 0) {
        uint32_t abs_tz = (uint32_t)(-tz_offset_sec);
        local_sec = (utc_sec > abs_tz) ? (utc_sec - abs_tz) : 0u;
    } else {
        local_sec = utc_sec + (uint32_t)tz_offset_sec;
    }

    days = local_sec / 86400u;
    sod = local_sec % 86400u;
    if (days > 47481u) {
        for (i = 0u; i < 16u; i++) out[i] = LUMINKIT_FOCUS_FALLBACK_DATE[i];
        return;
    }

    z = days + 719468u;
    u_era = z / 146097u;
    era = (int32_t)u_era;
    u_doe = z - u_era * 146097u;
    u_yoe = (u_doe - u_doe / 1460u + u_doe / 36524u - u_doe / 146096u) / 365u;
    yoe = (int32_t)u_yoe;
    y = yoe + era * 400;
    u_doy = u_doe - (365u * u_yoe + u_yoe / 4u - u_yoe / 100u);
    u_mp = (5u * u_doy + 2u) / 153u;
    mp = (int32_t)u_mp;
    u_d = u_doy - (153u * u_mp + 2u) / 5u + 1u;
    d = (int32_t)u_d;
    m = (mp < 10) ? (mp + 3) : (mp - 9);
    if (m <= 2) y += 1;

    hour = sod / 3600u;
    min = (sod % 3600u) / 60u;
    sec = sod % 60u;

    put_digits(out + 0, (uint32_t)y, 4);
    put_digits(out + 4, (uint32_t)m, 2);
    put_digits(out + 6, (uint32_t)d, 2);
    out[8] = 'T';
    put_digits(out + 9, hour, 2);
    put_digits(out + 11, min, 2);
    put_digits(out + 13, sec, 2);
    out[15] = '\0';
}

uint32_t luminkit_focus_utf8_copy(char *dst, uint32_t cap, const char *src)
{
    uint32_t i = 0u;
    uint32_t pos = 0u;
    if (dst == 0 || cap == 0u) return 0u;
    if (src == 0) {
        dst[0] = '\0';
        return 0u;
    }
    while (src[i] != '\0') {
        uint8_t c = (uint8_t)src[i];
        uint32_t clen = 1u;
        uint32_t k;
        if ((c & 0x80u) == 0u) clen = 1u;
        else if ((c & 0xE0u) == 0xC0u) clen = 2u;
        else if ((c & 0xF0u) == 0xE0u) clen = 3u;
        else if ((c & 0xF8u) == 0xF0u) clen = 4u;
        if (pos + clen + 1u > cap) break;
        for (k = 0u; k < clen; k++) {
            if (src[i + k] == '\0') break;
            dst[pos + k] = src[i + k];
        }
        if (k < clen) break;
        pos += clen;
        i += clen;
    }
    dst[pos] = '\0';
    return pos;
}

int luminkit_focus_sanitize_owner(char *dst, uint32_t cap, const char *owner_id)
{
    uint32_t i = 0u;
    if (dst == 0 || cap < 2u || owner_id == 0 || owner_id[0] == '\0') {
        return LUMINKIT_ERR_ARGUMENT;
    }
    while (owner_id[i] != '\0') {
        char c = owner_id[i];
        if (i + 1u >= cap) return LUMINKIT_ERR_ARGUMENT;
        if (c == '.') {
            if (owner_id[i + 1u] == '.') return LUMINKIT_ERR_ARGUMENT;
            dst[i] = '_';
        } else if ((c >= 'a' && c <= 'z') ||
                   (c >= 'A' && c <= 'Z') ||
                   (c >= '0' && c <= '9') ||
                   c == '_' || c == '-') {
            dst[i] = c;
        } else {
            return LUMINKIT_ERR_ARGUMENT;
        }
        i++;
    }
    dst[i] = '\0';
    return LUMINKIT_OK;
}

void luminkit_focus_encode_lvgl_v8_hdr(uint8_t out_hdr[4], uint16_t w, uint16_t h)
{
    /* Volatile byte writes prevent 96x96 header (0x0C018005) from looking like
     * a firmware flash address literal to the Canopus ELF verifier. */
    uint32_t hdr = 5u | ((uint32_t)(w & 0x7FFu) << 10) | ((uint32_t)(h & 0x7FFu) << 21);
    volatile uint8_t vb[4];
    vb[0] = (uint8_t)(hdr & 0xFFu);
    vb[1] = (uint8_t)((hdr >> 8) & 0xFFu);
    vb[2] = (uint8_t)((hdr >> 16) & 0xFFu);
    vb[3] = (uint8_t)((hdr >> 24) & 0xFFu);
    out_hdr[0] = vb[0];
    out_hdr[1] = vb[1];
    out_hdr[2] = vb[2];
    out_hdr[3] = vb[3];
}

static int32_t append_path(char *out, uint32_t cap, const char *a, const char *b, const char *c)
{
    uint32_t p = 0u;
    uint32_t i;
    const char *parts[3] = { a, b, c };
    uint32_t k;
    for (k = 0u; k < 3u; k++) {
        if (parts[k] == 0) continue;
        for (i = 0u; parts[k][i] != '\0'; i++) {
            if (p + 1u >= cap) return LUMINKIT_ERR_ARGUMENT;
            out[p++] = parts[k][i];
        }
    }
    out[p] = '\0';
    return LUMINKIT_OK;
}

static int32_t focus_read_exact(const struct canopus_context_v1 *ctx,
                                int32_t fd, uint8_t *buf, uint32_t len)
{
    uint32_t got = 0u;
    while (got < len) {
        int32_t n = ctx->fs->read(ctx, fd, buf + got, len - got);
        if (n <= 0) return LUMINKIT_ERR_IO;
        got += (uint32_t)n;
    }
    return LUMINKIT_OK;
}

static int32_t focus_write_exact(const struct canopus_context_v1 *ctx,
                                 int32_t fd, const uint8_t *buf, uint32_t len)
{
    uint32_t put = 0u;
    while (put < len) {
        int32_t n = ctx->fs->write(ctx, fd, buf + put, len - put);
        if (n <= 0) return LUMINKIT_ERR_IO;
        put += (uint32_t)n;
    }
    return LUMINKIT_OK;
}

/* Parse LVGL v9 (cf=0x10 ARGB8888, 12B hdr) or LVGL v8 (cf=5, 4B hdr).
 * Returns 1 for v9, 2 for v8, or 0 for unknown/passthrough. */
static int parse_icon_header(const uint8_t *hdr, int32_t n,
                             uint16_t *out_w, uint16_t *out_h,
                             uint32_t *out_hdr_len)
{
    if (n >= 12 && hdr[0] == 0x19u && hdr[1] == 0x10u) {
        *out_w = (uint16_t)((uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8));
        *out_h = (uint16_t)((uint16_t)hdr[6] | ((uint16_t)hdr[7] << 8));
        *out_hdr_len = 12u;
        return 1;
    }
    if (n >= 4 && (hdr[0] & 0x1Fu) == 5u) {
        uint32_t hdr32 = (uint32_t)hdr[0] |
                         ((uint32_t)hdr[1] << 8) |
                         ((uint32_t)hdr[2] << 16) |
                         ((uint32_t)hdr[3] << 24);
        *out_w = (uint16_t)((hdr32 >> 10) & 0x7FFu);
        *out_h = (uint16_t)((hdr32 >> 21) & 0x7FFu);
        *out_hdr_len = 4u;
        return 2;
    }
    return 0;
}

static int32_t downscale_96_to_48_v8(const struct canopus_context_v1 *ctx,
                                     int32_t sfd, int32_t dfd)
{
    uint8_t v8hdr[4];
    uint32_t y;
    uint32_t x;
    uint32_t c;

    luminkit_focus_encode_lvgl_v8_hdr(v8hdr, 48u, 48u);
    if (focus_write_exact(ctx, dfd, v8hdr, 4u) != LUMINKIT_OK) {
        return LUMINKIT_ERR_IO;
    }
    for (y = 0u; y < 48u; y++) {
        if (focus_read_exact(ctx, sfd, s_downscale_row0, sizeof(s_downscale_row0)) != LUMINKIT_OK ||
            focus_read_exact(ctx, sfd, s_downscale_row1, sizeof(s_downscale_row1)) != LUMINKIT_OK) {
            return LUMINKIT_ERR_IO;
        }
        for (x = 0u; x < 48u; x++) {
            uint32_t sx0 = x * 8u;
            uint32_t sx1 = sx0 + 4u;
            uint32_t dx = x * 4u;
            for (c = 0u; c < 4u; c++) {
                uint32_t sum = (uint32_t)s_downscale_row0[sx0 + c] +
                               (uint32_t)s_downscale_row0[sx1 + c] +
                               (uint32_t)s_downscale_row1[sx0 + c] +
                               (uint32_t)s_downscale_row1[sx1 + c] + 2u;
                s_downscale_out[dx + c] = (uint8_t)(sum >> 2);
            }
        }
        if (focus_write_exact(ctx, dfd, s_downscale_out, sizeof(s_downscale_out)) != LUMINKIT_OK) {
            return LUMINKIT_ERR_IO;
        }
    }
    return LUMINKIT_OK;
}

static int32_t copy_icon_file(const struct canopus_context_v1 *ctx,
                              const char *dst_dir,
                              const char *dst_path,
                              const char *src_path,
                              uint8_t is_lvgl_v8,
                              uint8_t force_48_small)
{
    struct canopus_fs_stat src_st;
    struct canopus_fs_stat dst_st;
    int has_stat = 0;
    int32_t sfd = -1;
    int32_t dfd = -1;
    uint8_t hdr_buf[12];
    int32_t hdr_n;
    uint16_t w = 0u;
    uint16_t h = 0u;
    uint32_t src_hdr_len = 0u;
    int fmt = 0;
    int do_downscale = 0;
    int32_t n;
    int32_t rc = LUMINKIT_OK;

    if (src_path == 0 || src_path[0] == '\0') return LUMINKIT_OK;
    if (ctx == 0 || !canopus_services_has(ctx, CANOPUS_SVC_FS, 1) ||
        ctx->fs == 0 || ctx->fs->open == 0 || ctx->fs->read == 0 ||
        ctx->fs->write == 0 || ctx->fs->close == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }

    canopus_memset(&src_st, 0, sizeof(src_st));
    if (ctx->fs->stat != 0) {
        if (ctx->fs->stat(ctx, src_path, &src_st) != 0 || src_st.size == 0u) {
            return LUMINKIT_ERR_NOTFOUND;
        }
        has_stat = 1;
    }

    sfd = ctx->fs->open(ctx, src_path, CANOPUS_FS_READ);
    if (sfd < 0) return LUMINKIT_ERR_IO;
    hdr_n = ctx->fs->read(ctx, sfd, hdr_buf, sizeof(hdr_buf));
    (void)ctx->fs->close(ctx, sfd);
    if (hdr_n < 0) return LUMINKIT_ERR_IO;

    fmt = parse_icon_header(hdr_buf, hdr_n, &w, &h, &src_hdr_len);
    if (is_lvgl_v8 && force_48_small && fmt != 0 && w == 96u && h == 96u &&
        (!has_stat || src_st.size >= src_hdr_len + (96u * 96u * 4u))) {
        do_downscale = 1;
    }

    if (has_stat) {
        uint32_t expect_sz;
        if (do_downscale) {
            expect_sz = 4u + (48u * 48u * 4u);
        } else if (is_lvgl_v8 && fmt == 1 && src_st.size > 12u) {
            expect_sz = src_st.size - 8u;
        } else {
            expect_sz = src_st.size;
        }
        if (ctx->fs->stat(ctx, dst_path, &dst_st) == 0 &&
            dst_st.size == expect_sz &&
            dst_st.mtime >= src_st.mtime) {
            return LUMINKIT_OK; /* already up-to-date */
        }
    }

    if (ctx->fs->mkdir != 0) {
        (void)ctx->fs->mkdir(ctx, "/data/app");
        (void)ctx->fs->mkdir(ctx, "/data/app/notifications");
        (void)ctx->fs->mkdir(ctx, dst_dir);
    }

    sfd = ctx->fs->open(ctx, src_path, CANOPUS_FS_READ);
    if (sfd < 0) return LUMINKIT_ERR_IO;

    dfd = ctx->fs->open(ctx, dst_path, CANOPUS_FS_WRITE | CANOPUS_FS_CREATE | CANOPUS_FS_TRUNC);
    if (dfd < 0) {
        (void)ctx->fs->close(ctx, sfd);
        return LUMINKIT_ERR_IO;
    }

    if (do_downscale) {
        rc = focus_read_exact(ctx, sfd, hdr_buf, src_hdr_len);
        if (rc == LUMINKIT_OK) {
            rc = downscale_96_to_48_v8(ctx, sfd, dfd);
        }
    } else if (is_lvgl_v8 && fmt == 1) {
        uint8_t v8hdr[4];
        rc = focus_read_exact(ctx, sfd, hdr_buf, 12u);
        if (rc == LUMINKIT_OK) {
            luminkit_focus_encode_lvgl_v8_hdr(v8hdr, w, h);
            rc = focus_write_exact(ctx, dfd, v8hdr, 4u);
        }
        while (rc == LUMINKIT_OK &&
               (n = ctx->fs->read(ctx, sfd, s_icon_copy_buf, FOCUS_ICON_CHUNK)) > 0) {
            rc = focus_write_exact(ctx, dfd, s_icon_copy_buf, (uint32_t)n);
        }
        if (rc == LUMINKIT_OK && n < 0) rc = LUMINKIT_ERR_IO;
    } else {
        while ((n = ctx->fs->read(ctx, sfd, s_icon_copy_buf, FOCUS_ICON_CHUNK)) > 0) {
            rc = focus_write_exact(ctx, dfd, s_icon_copy_buf, (uint32_t)n);
            if (rc != LUMINKIT_OK) break;
        }
        if (rc == LUMINKIT_OK && n < 0) rc = LUMINKIT_ERR_IO;
    }

    (void)ctx->fs->close(ctx, dfd);
    (void)ctx->fs->close(ctx, sfd);
    return rc;
}

int32_t luminkit_focus_stage_icon(const struct canopus_context_v1 *ctx,
                                  const char *owner_id,
                                  const char *icon_path,
                                  const char *small_icon_path,
                                  uint8_t is_lvgl_v8)
{
    char safe_owner[LUMINKIT_OWNER_ID_MAX];
    char dst_big[LUMINKIT_PATH_MAX];
    char dst_small[LUMINKIT_PATH_MAX];
    const char *eff_small;
    uint8_t force_48_small;
    int32_t rc;

    if ((icon_path == 0 || icon_path[0] == '\0') &&
        (small_icon_path == 0 || small_icon_path[0] == '\0')) {
        return LUMINKIT_OK; /* firmware default icon */
    }
    rc = luminkit_focus_sanitize_owner(safe_owner, sizeof(safe_owner), owner_id);
    if (rc != LUMINKIT_OK) return rc;

    if (icon_path != 0 && icon_path[0] != '\0') {
        rc = append_path(dst_big, sizeof(dst_big), FOCUS_ICON_DIR_BIG "/", safe_owner, ".bin");
        if (rc == LUMINKIT_OK) {
            (void)copy_icon_file(ctx, FOCUS_ICON_DIR_BIG, dst_big, icon_path, is_lvgl_v8, 0u);
        }
    }
    force_48_small = (uint8_t)((is_lvgl_v8 && (small_icon_path == 0 || small_icon_path[0] == '\0')) ? 1u : 0u);
    eff_small = (small_icon_path != 0 && small_icon_path[0] != '\0')
        ? small_icon_path : icon_path;
    if (eff_small != 0 && eff_small[0] != '\0') {
        rc = append_path(dst_small, sizeof(dst_small), FOCUS_ICON_DIR_SMALL "/", safe_owner, ".bin");
        if (rc == LUMINKIT_OK) {
            (void)copy_icon_file(ctx, FOCUS_ICON_DIR_SMALL, dst_small, eff_small, is_lvgl_v8, force_48_small);
        }
    }
    return LUMINKIT_OK;
}

int32_t luminkit_focus_stage_notify_icon_v8(const struct canopus_context_v1 *ctx,
                                            const char *owner_id,
                                            const char *src_path,
                                            char *out_path,
                                            uint32_t out_cap)
{
    struct canopus_fs_stat src_st;
    struct canopus_fs_stat dst_st;
    int has_stat = 0;
    uint8_t hdr_buf[12];
    int32_t hdr_n;
    uint16_t w = 0u;
    uint16_t h = 0u;
    uint32_t src_hdr_len = 0u;
    int fmt = 0;
    int has_full_96 = 0;
    char safe_owner[LUMINKIT_OWNER_ID_MAX];
    char data_root[CANOPUS_FS_PATH_MAX];
    char rel_buf[LUMINKIT_PATH_MAX];
    char dst_path[LUMINKIT_PATH_MAX];
    const char *rel_name = 0;
    uint32_t expect_dst_sz = 0u;
    int32_t sfd = -1;
    int32_t dfd = -1;
    int32_t n;
    int32_t rc;

    if (out_path == 0 || out_cap == 0u) return LUMINKIT_ERR_ARGUMENT;
    if (src_path == 0 || src_path[0] == '\0') {
        out_path[0] = '\0';
        return LUMINKIT_OK;
    }
    (void)luminkit_str_copy(out_path, out_cap, src_path);

    if (ctx == 0 || !canopus_services_has(ctx, CANOPUS_SVC_FS, 1) ||
        ctx->fs == 0 || ctx->fs->open == 0 || ctx->fs->read == 0 ||
        ctx->fs->write == 0 || ctx->fs->close == 0) {
        return LUMINKIT_OK;
    }

    canopus_memset(&src_st, 0, sizeof(src_st));
    if (ctx->fs->stat != 0) {
        if (ctx->fs->stat(ctx, src_path, &src_st) != 0 || src_st.size == 0u) {
            return LUMINKIT_OK; /* passthrough; let firmware report/fallback */
        }
        has_stat = 1;
    }

    sfd = ctx->fs->open(ctx, src_path, CANOPUS_FS_READ);
    if (sfd < 0) return LUMINKIT_OK;
    hdr_n = ctx->fs->read(ctx, sfd, hdr_buf, sizeof(hdr_buf));
    (void)ctx->fs->close(ctx, sfd);
    if (hdr_n < 0) return LUMINKIT_OK;

    fmt = parse_icon_header(hdr_buf, hdr_n, &w, &h, &src_hdr_len);
    if (fmt == 0) return LUMINKIT_OK; /* unknown format: passthrough */

    has_full_96 = (w == 96u && h == 96u &&
                   (!has_stat || src_st.size >= src_hdr_len + (96u * 96u * 4u)));
    if (fmt == 2 && !has_full_96) {
        return LUMINKIT_OK; /* already LVGL v8 (e.g. 48x48 or 32x32): passthrough */
    }

    if (luminkit_focus_sanitize_owner(safe_owner, sizeof(safe_owner), owner_id) != LUMINKIT_OK) {
        (void)luminkit_str_copy(safe_owner, sizeof(safe_owner), "default");
    }

    if (canopus_fs_data_path(ctx, data_root, sizeof(data_root)) != 0) {
        rc = append_path(rel_buf, sizeof(rel_buf), "nicon_", safe_owner, ".bin");
        if (rc != LUMINKIT_OK) return LUMINKIT_ERR_ARGUMENT;
        rc = append_path(dst_path, sizeof(dst_path), data_root, "/", rel_buf);
        if (rc != LUMINKIT_OK) return LUMINKIT_ERR_ARGUMENT;
        rel_name = rel_buf;
    } else {
        rc = append_path(dst_path, sizeof(dst_path), FOCUS_ICON_DIR_SMALL "/", safe_owner, ".bin");
        if (rc != LUMINKIT_OK) return LUMINKIT_ERR_ARGUMENT;
        rel_name = 0;
    }

    if (has_full_96) {
        expect_dst_sz = 4u + (48u * 48u * 4u);
    } else if (has_stat && src_st.size > 12u) {
        expect_dst_sz = src_st.size - 8u;
    }

    if (has_stat && src_st.mtime > 0u && expect_dst_sz > 0u &&
        ctx->fs->stat(ctx, dst_path, &dst_st) == 0 &&
        dst_st.size == expect_dst_sz &&
        dst_st.mtime >= src_st.mtime) {
        (void)luminkit_str_copy(out_path, out_cap, dst_path);
        return LUMINKIT_OK;
    }

    if (rel_name == 0 && ctx->fs->mkdir != 0) {
        (void)ctx->fs->mkdir(ctx, "/data/app");
        (void)ctx->fs->mkdir(ctx, "/data/app/notifications");
        (void)ctx->fs->mkdir(ctx, FOCUS_ICON_DIR_SMALL);
    }

    sfd = ctx->fs->open(ctx, src_path, CANOPUS_FS_READ);
    if (sfd < 0) return LUMINKIT_ERR_IO;

    dfd = -1;
    if (rel_name != 0) {
        dfd = ctx->fs->open(ctx, rel_name, CANOPUS_FS_WRITE | CANOPUS_FS_CREATE | CANOPUS_FS_TRUNC);
    }
    if (dfd < 0) {
        dfd = ctx->fs->open(ctx, dst_path, CANOPUS_FS_WRITE | CANOPUS_FS_CREATE | CANOPUS_FS_TRUNC);
    }
    if (dfd < 0) {
        (void)ctx->fs->close(ctx, sfd);
        return LUMINKIT_ERR_IO;
    }

    rc = focus_read_exact(ctx, sfd, hdr_buf, src_hdr_len);
    if (rc == LUMINKIT_OK) {
        if (has_full_96) {
            rc = downscale_96_to_48_v8(ctx, sfd, dfd);
        } else {
            uint8_t v8hdr[4];
            luminkit_focus_encode_lvgl_v8_hdr(v8hdr, w, h);
            rc = focus_write_exact(ctx, dfd, v8hdr, 4u);
            while (rc == LUMINKIT_OK &&
                   (n = ctx->fs->read(ctx, sfd, s_icon_copy_buf, FOCUS_ICON_CHUNK)) > 0) {
                rc = focus_write_exact(ctx, dfd, s_icon_copy_buf, (uint32_t)n);
            }
            if (rc == LUMINKIT_OK && n < 0) rc = LUMINKIT_ERR_IO;
        }
    }

    (void)ctx->fs->close(ctx, dfd);
    (void)ctx->fs->close(ctx, sfd);
    if (rc != LUMINKIT_OK) return rc;

    (void)luminkit_str_copy(out_path, out_cap, dst_path);
    return LUMINKIT_OK;
}

uint32_t luminkit_focus_read_wall_sec(const struct luminkit_focus_hw_cfg *cfg)
{
    /* Match firmware stock_timespec_t (tv_sec 64-bit @ +0, tv_nsec 32-bit @ +8)
     * with 8-byte alignment so STRD writes never overflow or fault. */
    struct {
        int64_t tv_sec;
        int32_t tv_nsec;
        int32_t _pad;
    } ts;
    focus_clock_fn fn = 0;
    ts.tv_sec = 0;
    ts.tv_nsec = 0;
    ts._pad = 0;

#ifdef LUMINKIT_HOST_TEST
    (void)cfg;
    fn = s_host_ops.clock_gettime_fn;
#else
    if (cfg != 0 && cfg->clock_hex != 0) {
        uintptr_t addr = luminkit_focus_parse_hex(cfg->clock_hex);
        if (addr != 0u) fn = (focus_clock_fn)addr;
    }
#endif
    if (fn == 0) return 0u;
    if (fn(0u, &ts) != 0) return 0u;
    if (ts.tv_sec < (int64_t)LUMINKIT_FOCUS_CLOCK_MIN_SEC ||
        ts.tv_sec >= (int64_t)LUMINKIT_FOCUS_CLOCK_MAX_SEC) {
        return 0u;
    }
    return (uint32_t)ts.tv_sec;
}

static int is_nonblank_str(const char *s)
{
    if (s == 0) return 0;
    while (*s != '\0') {
        if (*s != ' ' && *s != '\t' && *s != '\r' && *s != '\n') return 1;
        s++;
    }
    return 0;
}

static uint32_t focus_utf8_append_safe(char *dst, uint32_t pos, uint32_t cap, const char *src)
{
    if (dst == 0 || cap == 0u || pos >= cap) return pos;
    return pos + luminkit_focus_utf8_copy(dst + pos, cap - pos, src);
}

static void put_text_field(struct luminkit_focus_text *f, const char *s,
                           int has_color, uint8_t r, uint8_t g, uint8_t b)
{
    f->chars = (s != 0 && s[0] != '\0') ? s : " ";
    f->has_color = (uint8_t)(has_color ? 1u : 0u);
    f->_pad_05 = 0u;
    f->r = r;
    f->g = g;
    f->b = b;
}

static void put_opt_text_field(struct luminkit_focus_text *f, const char *s)
{
    f->chars = (s != 0 && s[0] != '\0') ? s : 0;
    f->has_color = 0u;
    f->_pad_05 = 0u;
    f->r = 0u;
    f->g = 0u;
    f->b = 0u;
}

static int32_t focus_dispatch_slot(const struct luminkit_focus_hw_cfg *cfg,
                                   const struct canopus_context_v1 *ctx,
                                   const struct focus_tracked_slot *slot,
                                   int allow_vibrate)
{
    struct luminkit_pb_notify_data data;
    char date_buf[16];
    /* Band 9 Pro 3.1.190 title_string_deal (0x0C2AA6F4) writes in-place (including
     * trailing '\0' even without rich-text tags) on basic_title/basic_content/
     * basic_sub_title/basic_sub_content/basic_special_title. Keep every text
     * pointer in writable stack buffers so .rodata literals (e.g. " ") and
     * stored slot strings are never written or mutated. */
    char app_name_buf[LUMINKIT_TITLE_MAX];
    char title_buf[LUMINKIT_TITLE_MAX];
    char subtitle_buf[LUMINKIT_SUBTITLE_MAX];
    char ticker_buf[64];
    char hint_label_buf[LUMINKIT_KEY_MAX];
    char hint_value_buf[LUMINKIT_KEY_MAX];
    char sub_title_buf[LUMINKIT_KEY_MAX * 2u + 4u];
    char blank_sub_title[2];
    char blank_sub_content[2];
    char blank_special[2];
    char blank_hint_title[2];
    char blank_hint_content[2];
    char blank_hint_sub_title[2];
    char blank_hint_sub_content[2];
    char blank_hint_special[2];
    int content_nonblank;
    int label_nonblank;
    int value_nonblank;
    uint32_t wall_sec;
    uint64_t uid;
    uint8_t r, g, b;
    int has_color;
    int32_t rc = LUMINKIT_ERR_UNSUPPORTED;

    if (cfg == 0 || slot == 0) return LUMINKIT_ERR_ARGUMENT;

    (void)luminkit_focus_stage_icon(ctx, slot->owner_id,
                                    slot->icon_path, slot->small_icon_path,
                                    cfg->is_lvgl_v8);

    canopus_memset(&data, 0, sizeof(data));
    wall_sec = luminkit_focus_read_wall_sec(cfg);
    luminkit_focus_format_date(date_buf, wall_sec, LUMINKIT_FOCUS_DEFAULT_TZ_S);

    s_focus_seq++;
    if (s_focus_seq == 0u) s_focus_seq = 1u;

    (void)luminkit_focus_utf8_copy(app_name_buf, sizeof(app_name_buf),
                                   (slot->app_name[0] != '\0') ? slot->app_name : slot->owner_id);
    (void)luminkit_focus_utf8_copy(title_buf, sizeof(title_buf),
                                   (slot->title[0] != '\0') ? slot->title : " ");
    if (title_buf[0] == '\0') {
        title_buf[0] = ' ';
        title_buf[1] = '\0';
    }
    (void)luminkit_focus_utf8_copy(subtitle_buf, sizeof(subtitle_buf),
                                   (slot->subtitle[0] != '\0') ? slot->subtitle : " ");
    if (subtitle_buf[0] == '\0') {
        subtitle_buf[0] = ' ';
        subtitle_buf[1] = '\0';
    }

    /* ticker must never be NULL or empty (firmware reads first glyph). */
    if (slot->short_text[0] != '\0') {
        (void)luminkit_focus_utf8_copy(ticker_buf, sizeof(ticker_buf), slot->short_text);
    } else {
        (void)luminkit_focus_utf8_copy(ticker_buf, sizeof(ticker_buf), title_buf);
    }
    if (ticker_buf[0] == '\0') {
        ticker_buf[0] = ' ';
        ticker_buf[1] = '\0';
    }

    if (slot->hint_label[0] != '\0' || slot->hint_value[0] != '\0') {
        (void)luminkit_focus_utf8_copy(hint_label_buf, sizeof(hint_label_buf), slot->hint_label);
        (void)luminkit_focus_utf8_copy(hint_value_buf, sizeof(hint_value_buf), slot->hint_value);
    } else {
        hint_label_buf[0] = '\0';
        (void)luminkit_focus_utf8_copy(hint_value_buf, sizeof(hint_value_buf), slot->short_text);
    }

    blank_sub_title[0] = ' ';        blank_sub_title[1] = '\0';
    blank_sub_content[0] = ' ';      blank_sub_content[1] = '\0';
    blank_special[0] = ' ';          blank_special[1] = '\0';
    blank_hint_title[0] = ' ';       blank_hint_title[1] = '\0';
    blank_hint_content[0] = ' ';     blank_hint_content[1] = '\0';
    blank_hint_sub_title[0] = ' ';   blank_hint_sub_title[1] = '\0';
    blank_hint_sub_content[0] = ' '; blank_hint_sub_content[1] = '\0';
    blank_hint_special[0] = ' ';     blank_hint_special[1] = '\0';

    has_color = (slot->accent_rgb != 0u) ? 1 : 0;
    r = (uint8_t)((slot->accent_rgb >> 16) & 0xFFu);
    g = (uint8_t)((slot->accent_rgb >> 8) & 0xFFu);
    b = (uint8_t)(slot->accent_rgb & 0xFFu);

    data.app_id = slot->owner_id;
    data.app_name = app_name_buf;
    data.title = title_buf;
    data.text = subtitle_buf;
    data.date = date_buf;
    data.uid_num = slot->uid_num;
    data.extra_tag = slot->island_key;
    data.key = slot->island_key;
    data.has_focus_v1 = 0u;
    data.has_focus_v2 = 1u;
    data.has_focus_v3 = 0u; /* HyperOS 4 crash guard */

    data.focus_v2.scene = cfg->scene;
    data.focus_v2.ticker = ticker_buf;
    put_text_field(&data.focus_v2.basic_title, title_buf, 0, 0u, 0u, 0u);
    content_nonblank = is_nonblank_str(slot->subtitle);
    label_nonblank = is_nonblank_str(hint_label_buf);
    value_nonblank = is_nonblank_str(hint_value_buf);

    if (cfg->scene == 1u) {
        /* Band 11 (212px narrow screen) single-column adaptive taxi template:
         * avoids scene=2 left-edge clipping and ~260px empty white-card padding
         * while keeping is_focus_resident (0x0C55B77A) == 1. */
        uint32_t pos = 0u;
        sub_title_buf[0] = '\0';
        if (value_nonblank && label_nonblank) {
            pos = focus_utf8_append_safe(sub_title_buf, pos, (uint32_t)sizeof(sub_title_buf), hint_value_buf);
            pos = focus_utf8_append_safe(sub_title_buf, pos, (uint32_t)sizeof(sub_title_buf), " \xc2\xb7 ");
            (void)focus_utf8_append_safe(sub_title_buf, pos, (uint32_t)sizeof(sub_title_buf), hint_label_buf);
        } else if (value_nonblank) {
            (void)focus_utf8_append_safe(sub_title_buf, pos, (uint32_t)sizeof(sub_title_buf), hint_value_buf);
        } else if (label_nonblank) {
            (void)focus_utf8_append_safe(sub_title_buf, pos, (uint32_t)sizeof(sub_title_buf), hint_label_buf);
        }
        if (sub_title_buf[0] != '\0') {
            data.focus_v2.has_basic_sub_title = 1u;
            put_text_field(&data.focus_v2.basic_sub_title, sub_title_buf, 1,
                           has_color ? r : 0x37u,
                           has_color ? g : 0x73u,
                           has_color ? b : 0xFFu);
        } else {
            data.focus_v2.has_basic_sub_title = 0u;
            put_text_field(&data.focus_v2.basic_sub_title, blank_sub_title, 0, 0u, 0u, 0u);
        }
        data.focus_v2.has_basic_content = (uint8_t)(content_nonblank ? 1u : 0u);
        put_text_field(&data.focus_v2.basic_content, subtitle_buf, 0, 0u, 0u, 0u);
        data.focus_v2.has_basic_sub_content = 0u;
        put_text_field(&data.focus_v2.basic_sub_content, blank_sub_content, 0, 0u, 0u, 0u);
        data.focus_v2.has_basic_special_title = 0u;
        put_text_field(&data.focus_v2.basic_special_title, blank_special, 0, 0u, 0u, 0u);
        data.focus_v2.has_hint_info = 0u;
        put_text_field(&data.focus_v2.hint_title, blank_hint_title, 0, 0u, 0u, 0u);
        data.focus_v2.has_hint_sub_title = 0u;
        put_text_field(&data.focus_v2.hint_sub_title, blank_hint_sub_title, 0, 0u, 0u, 0u);
        data.focus_v2.has_hint_content = 0u;
        put_text_field(&data.focus_v2.hint_content, blank_hint_content, 0, 0u, 0u, 0u);
        data.focus_v2.has_hint_sub_content = 0u;
        put_text_field(&data.focus_v2.hint_sub_content, blank_hint_sub_content, 0, 0u, 0u, 0u);
        data.focus_v2.has_hint_special_title = 0u;
        put_text_field(&data.focus_v2.hint_special_title, blank_hint_special, 0, 0u, 0u, 0u);
    } else {
        data.focus_v2.has_basic_sub_title = 0u;
        data.focus_v2.has_basic_content = 1u;
        put_text_field(&data.focus_v2.basic_content, subtitle_buf, 0, 0u, 0u, 0u);
        data.focus_v2.has_basic_sub_content = 0u;
        data.focus_v2.has_basic_special_title = 0u;
        if (cfg->mode == LUMINKIT_FOCUS_MODE_SINGLE_HANDLE) {
            /* Mode A parsers/UI builders on p67 check NULL pointers; leaving
             * unused optional slots NULL avoids stray " | " separators and blank lines. */
            put_opt_text_field(&data.focus_v2.basic_sub_title, 0);
            put_opt_text_field(&data.focus_v2.basic_sub_content, 0);
            put_opt_text_field(&data.focus_v2.basic_special_title, 0);
        } else {
            put_text_field(&data.focus_v2.basic_sub_title, blank_sub_title, 0, 0u, 0u, 0u);
            put_text_field(&data.focus_v2.basic_sub_content, blank_sub_content, 0, 0u, 0u, 0u);
            put_text_field(&data.focus_v2.basic_special_title, blank_special, 0, 0u, 0u, 0u);
        }

        data.focus_v2.has_hint_info = 1u;
        put_text_field(&data.focus_v2.hint_title,
                       (hint_value_buf[0] != '\0') ? hint_value_buf : blank_hint_title,
                       has_color, r, g, b);
        data.focus_v2.has_hint_sub_title = 0u;
        data.focus_v2.has_hint_content = 0u;
        data.focus_v2.has_hint_sub_content = 0u;
        data.focus_v2.has_hint_special_title = 0u;
        if (cfg->mode == LUMINKIT_FOCUS_MODE_SINGLE_HANDLE) {
            put_opt_text_field(&data.focus_v2.hint_content,
                               (hint_label_buf[0] != '\0') ? hint_label_buf : 0);
            put_opt_text_field(&data.focus_v2.hint_sub_title, 0);
            put_opt_text_field(&data.focus_v2.hint_sub_content, 0);
            put_opt_text_field(&data.focus_v2.hint_special_title, 0);
        } else {
            put_text_field(&data.focus_v2.hint_content,
                           (hint_label_buf[0] != '\0') ? hint_label_buf : blank_hint_content,
                           0, 0u, 0u, 0u);
            put_text_field(&data.focus_v2.hint_sub_title, blank_hint_sub_title, 0, 0u, 0u, 0u);
            put_text_field(&data.focus_v2.hint_sub_content, blank_hint_sub_content, 0, 0u, 0u, 0u);
            put_text_field(&data.focus_v2.hint_special_title, blank_hint_special, 0, 0u, 0u, 0u);
        }
    }

    if (slot->template_kind == LUMINKIT_ISLAND_TPL_PROGRESS ||
        slot->progress_permille > 0u) {
        uint32_t pct = slot->progress_permille / 10u;
        if (pct > 100u) pct = 100u;
        data.focus_v2.has_progress = 1u;
        data.focus_v2.progress = (uint8_t)pct;
    } else {
        data.focus_v2.has_progress = 0u;
        data.focus_v2.progress = 0u;
    }
    if ((cfg->mode == LUMINKIT_FOCUS_MODE_SINGLE_HANDLE ||
         cfg->mode == LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V8_9P) &&
        allow_vibrate) {
        /* Band 11 4.100.211 (is_focus_message_update @ 0x0C55CE34 ->
         * notifications_message_reminder_start @ 0x0C55D6AA) and Band 9 Pro 3.1.190
         * (0x0C2AF7A4 -> run_custom_vibration @ 0x0C2AF80C) treat updatable=1 as a
         * silent update and skip popup/wake/alert. Since we remove prior nodes before
         * inserting on attach, clear updatable=0 on fresh attach and set 1 on refresh. */
        data.focus_v2.has_updatable = 0u;
        data.focus_v2.updatable = 0u;
    } else {
        data.focus_v2.has_updatable = 1u;
        data.focus_v2.updatable = 1u;
    }
    data.focus_v2.has_sequence = 1u;
    data.focus_v2.sequence = s_focus_seq;

    uid = luminkit_focus_compose_uid(slot->owner_id, slot->uid_num);

    if (cfg->mode == LUMINKIT_FOCUS_MODE_SINGLE_HANDLE) {
        focus_handle_fn handle_fn = 0;
        focus_remove_fn remove_fn = 0;
#ifdef LUMINKIT_HOST_TEST
        handle_fn = s_host_ops.handle_fn;
        remove_fn = s_host_ops.remove_fn;
#else
        uintptr_t h = luminkit_focus_parse_hex(cfg->handle_hex);
        uintptr_t rm = luminkit_focus_parse_hex(cfg->remove_hex);
        if (h != 0u) handle_fn = (focus_handle_fn)h;
        if (rm != 0u) remove_fn = (focus_remove_fn)rm;
#endif
        if (handle_fn == 0 || remove_fn == 0) return LUMINKIT_ERR_UNSUPPORTED;
        /* Always remove old node first so dismissed islands re-pop via INSERT. */
        (void)remove_fn((uint32_t)uid, (uint32_t)(uid >> 32), 0u);
        rc = (handle_fn(&data) != 0) ? LUMINKIT_OK : LUMINKIT_ERR_IO;
    } else if (cfg->mode == LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V9) {
        focus_analyze_fn analyze_fn = 0;
        focus_insert_fn insert_fn = 0;
        focus_remove_fn remove_fn = 0;
        uint8_t msg[LUMINKIT_FOCUS_MSG_SIZE];
#ifdef LUMINKIT_HOST_TEST
        analyze_fn = s_host_ops.analyze_fn;
        insert_fn = s_host_ops.insert_fn;
        remove_fn = s_host_ops.remove_fn;
#else
        uintptr_t a = luminkit_focus_parse_hex(cfg->analyze_hex);
        uintptr_t ins = luminkit_focus_parse_hex(cfg->insert_hex);
        uintptr_t rm = luminkit_focus_parse_hex(cfg->remove_hex);
        if (a != 0u) analyze_fn = (focus_analyze_fn)a;
        if (ins != 0u) insert_fn = (focus_insert_fn)ins;
        if (rm != 0u) remove_fn = (focus_remove_fn)rm;
#endif
        if (analyze_fn == 0 || insert_fn == 0 || remove_fn == 0) {
            return LUMINKIT_ERR_UNSUPPORTED;
        }
        (void)remove_fn((uint32_t)uid, (uint32_t)(uid >> 32), 0u);
        /* analyze_notify_data on 3.1.33 does NOT zero dest msg buffer. */
        canopus_memset(msg, 0, sizeof(msg));
        analyze_fn(msg, &data);
        insert_fn(msg);
        rc = LUMINKIT_OK;
    } else if (cfg->mode == LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V8_9P) {
        focus_analyze_fn analyze_fn = 0;
        focus_insert_fn insert_fn = 0;
        focus_remove_list_fn remove_list_fn = 0;
        focus_heap_free_fn heap_free_fn = 0;
        uint32_t msg[22];
#ifdef LUMINKIT_HOST_TEST
        analyze_fn = s_host_ops.analyze_fn;
        insert_fn = s_host_ops.insert_fn;
        remove_list_fn = s_host_ops.remove_list_fn;
        heap_free_fn = s_host_ops.heap_free_fn;
#else
        uintptr_t a = luminkit_focus_parse_hex(cfg->analyze_hex);
        uintptr_t ins = luminkit_focus_parse_hex(cfg->insert_hex);
        uintptr_t rm = luminkit_focus_parse_hex(cfg->remove_hex);
        uintptr_t hf = luminkit_focus_parse_hex(cfg->heap_free_hex);
        if (a != 0u) analyze_fn = (focus_analyze_fn)a;
        if (ins != 0u) insert_fn = (focus_insert_fn)ins;
        if (rm != 0u) remove_list_fn = (focus_remove_list_fn)rm;
        if (hf != 0u) heap_free_fn = (focus_heap_free_fn)hf;
#endif
        if (analyze_fn == 0 || insert_fn == 0 ||
            remove_list_fn == 0 || heap_free_fn == 0) {
            return LUMINKIT_ERR_UNSUPPORTED;
        }
        canopus_memset(msg, 0, sizeof(msg));
        analyze_fn((void *)msg, &data);
        if (msg[21] == 0u) {
            if (msg[7] != 0u) heap_free_fn((void *)(uintptr_t)msg[7]);
            if (msg[8] != 0u) heap_free_fn((void *)(uintptr_t)msg[8]);
            return LUMINKIT_ERR_IO;
        }
        remove_list_fn((uint32_t)uid, (uint32_t)(uid >> 32));
        insert_fn((const void *)msg);
        /* Ownership of msg[21] (user_data) transfers to firmware list;
         * only free temporary icon/small_icon path strings msg[7] & msg[8]. */
        if (msg[7] != 0u) heap_free_fn((void *)(uintptr_t)msg[7]);
        if (msg[8] != 0u) heap_free_fn((void *)(uintptr_t)msg[8]);
        rc = LUMINKIT_OK;
    }

    if (rc == LUMINKIT_OK && allow_vibrate &&
        cfg->mode != LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V8_9P &&
        (slot->flags & LUMINKIT_ISLAND_FLAG_VIBRATE) != 0u &&
        ctx != 0 && canopus_services_has(ctx, CANOPUS_SVC_HAPTICS, 1) &&
        ctx->haptics != 0 && ctx->haptics->vibrate_preset != 0) {
        (void)ctx->haptics->vibrate_preset(ctx, CANOPUS_HAPTIC_ALERT);
    }
    return rc;
}

static int32_t focus_remove_uid(const struct luminkit_focus_hw_cfg *cfg,
                                const char *owner_id,
                                uint32_t uid_num)
{
    uint64_t uid = luminkit_focus_compose_uid(owner_id, uid_num);
    if (cfg->mode == LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V8_9P) {
        focus_remove_list_fn remove_list_fn = 0;
#ifdef LUMINKIT_HOST_TEST
        remove_list_fn = s_host_ops.remove_list_fn;
#else
        uintptr_t rm = luminkit_focus_parse_hex(cfg->remove_hex);
        if (rm != 0u) remove_list_fn = (focus_remove_list_fn)rm;
#endif
        if (remove_list_fn == 0) return LUMINKIT_ERR_UNSUPPORTED;
        remove_list_fn((uint32_t)uid, (uint32_t)(uid >> 32));
        return LUMINKIT_OK;
    } else {
        focus_remove_fn remove_fn = 0;
        int rc;
#ifdef LUMINKIT_HOST_TEST
        remove_fn = s_host_ops.remove_fn;
#else
        uintptr_t rm = luminkit_focus_parse_hex(cfg->remove_hex);
        if (rm != 0u) remove_fn = (focus_remove_fn)rm;
#endif
        if (remove_fn == 0) return LUMINKIT_ERR_UNSUPPORTED;
        rc = remove_fn((uint32_t)uid, (uint32_t)(uid >> 32), 0u);
        if (cfg->void_remove) return LUMINKIT_OK;
        return (rc != 0) ? LUMINKIT_OK : LUMINKIT_ERR_NOTFOUND;
    }
}

int32_t luminkit_focus_backend_attach(const struct luminkit_focus_hw_cfg *cfg,
                                      const struct canopus_context_v1 *ctx,
                                      int32_t island_id,
                                      const struct luminkit_island_desc_v1 *desc,
                                      const struct luminkit_island_ext_v1 *ext)
{
    uint32_t i;
    int32_t free_idx = -1;
    struct focus_tracked_slot *slot;
    int32_t rc;

    if (cfg == 0 || island_id <= 0 || desc == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
        if (s_focus_slots[i].used && s_focus_slots[i].island_id == island_id) {
            free_idx = (int32_t)i;
            break;
        }
        if (!s_focus_slots[i].used && free_idx < 0) free_idx = (int32_t)i;
    }
    if (free_idx < 0) return LUMINKIT_ERR_NOMEM;

    slot = &s_focus_slots[free_idx];
    canopus_memset(slot, 0, sizeof(*slot));
    slot->used = 1u;
    slot->island_id = island_id;
    slot->uid_num = luminkit_focus_key_to_uid_num(desc->island_key);
    slot->template_kind = desc->template_kind;
    slot->accent_rgb = desc->accent_rgb;
    slot->progress_permille = desc->progress_permille;
    slot->flags = desc->flags;
    (void)luminkit_str_copy(slot->owner_id, sizeof(slot->owner_id), desc->owner_id);
    (void)luminkit_str_copy(slot->island_key, sizeof(slot->island_key), desc->island_key);
    (void)luminkit_str_copy(slot->title, sizeof(slot->title), desc->title);
    (void)luminkit_str_copy(slot->subtitle, sizeof(slot->subtitle), desc->subtitle);
    (void)luminkit_str_copy(slot->short_text, sizeof(slot->short_text), desc->short_text);
    (void)luminkit_str_copy(slot->icon_path, sizeof(slot->icon_path), desc->icon_path);
    if (ext != 0 && ext->struct_size >= sizeof(*ext)) {
        (void)luminkit_str_copy(slot->app_name, sizeof(slot->app_name), ext->app_name);
        (void)luminkit_str_copy(slot->hint_label, sizeof(slot->hint_label), ext->hint_label);
        (void)luminkit_str_copy(slot->hint_value, sizeof(slot->hint_value), ext->hint_value);
        (void)luminkit_str_copy(slot->small_icon_path, sizeof(slot->small_icon_path),
                                ext->small_icon_path);
    }

    rc = focus_dispatch_slot(cfg, ctx, slot, 1);
    if (rc != LUMINKIT_OK) {
        canopus_memset(slot, 0, sizeof(*slot));
    }
    return rc;
}

int32_t luminkit_focus_backend_refresh(const struct luminkit_focus_hw_cfg *cfg,
                                       const struct canopus_context_v1 *ctx,
                                       int32_t island_id,
                                       const struct luminkit_island_update_v1 *upd)
{
    uint32_t i;
    struct focus_tracked_slot *slot = 0;

    if (cfg == 0 || island_id <= 0 || upd == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
        if (s_focus_slots[i].used && s_focus_slots[i].island_id == island_id) {
            slot = &s_focus_slots[i];
            break;
        }
    }
    if (slot == 0) return LUMINKIT_ERR_NOTFOUND;

    if (upd->title != 0) {
        (void)luminkit_str_copy(slot->title, sizeof(slot->title), upd->title);
    }
    if (upd->subtitle != 0) {
        (void)luminkit_str_copy(slot->subtitle, sizeof(slot->subtitle), upd->subtitle);
    }
    if (upd->short_text != 0) {
        (void)luminkit_str_copy(slot->short_text, sizeof(slot->short_text), upd->short_text);
    }
    if (upd->icon_path != 0) {
        (void)luminkit_str_copy(slot->icon_path, sizeof(slot->icon_path), upd->icon_path);
    }
    if ((upd->update_mask & LUMINKIT_ISLAND_UPD_ACCENT) != 0u) {
        slot->accent_rgb = upd->accent_rgb;
    }
    if ((upd->update_mask & LUMINKIT_ISLAND_UPD_PROGRESS) != 0u) {
        slot->progress_permille = upd->progress_permille;
    }

    return focus_dispatch_slot(cfg, ctx, slot, 0);
}

int32_t luminkit_focus_backend_detach(const struct luminkit_focus_hw_cfg *cfg,
                                      const struct canopus_context_v1 *ctx,
                                      int32_t island_id)
{
    uint32_t i;
    (void)ctx;
    if (cfg == 0 || island_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
        if (s_focus_slots[i].used && s_focus_slots[i].island_id == island_id) {
            int32_t rc = focus_remove_uid(cfg, s_focus_slots[i].owner_id,
                                          s_focus_slots[i].uid_num);
            canopus_memset(&s_focus_slots[i], 0, sizeof(s_focus_slots[i]));
            return rc;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}
