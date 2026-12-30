/*
 * ipc_mailbox.c — Zero-malloc freestanding JSON mailbox bridge for QuickApps.
 */
#include "luminkit_ipc_mailbox.h"
#include "luminkit_core.h"
#include "canopus_memory.h"

struct ipc_mailbox_slot {
    uint8_t used;
    uint8_t pad[3];
    uint32_t last_size;
    uint32_t last_mtime;
    uint32_t last_hash;
    uint32_t last_seq;
    char last_app_id[LUMINKIT_OWNER_ID_MAX];
    char req_path[LUMINKIT_PATH_MAX];
    char ack_path[LUMINKIT_PATH_MAX];
};

static struct {
    const struct canopus_context_v1 *ctx;
    int32_t timer_id;
    uint32_t elapsed_ms;
    uint8_t running;
    uint8_t pad[3];
    struct ipc_mailbox_slot boxes[LUMINKIT_IPC_MAX_MAILBOXES];
    char rx_buf[LUMINKIT_IPC_MAX_BYTES + 1u];
    char tx_buf[512];
} s_ipc;

/* Deduplication cache indexed by app_id (survives shared mailbox reuse). */
struct ipc_dedup_slot {
    uint8_t used;
    uint8_t pad[3];
    uint32_t last_seq;
    char app_id[LUMINKIT_OWNER_ID_MAX];
};
static struct ipc_dedup_slot s_dedup[LUMINKIT_IPC_MAX_MAILBOXES];

static const char *const k_shared_req_paths[] = {
    "/data/files/" LUMINKIT_IPC_REQ_FILENAME,
    "/data/cache/" LUMINKIT_IPC_REQ_FILENAME,
};

static const char *const k_quickapp_roots[] = {
    "/data/app/quickapp",
    "/data/quickapp/files",
    "/data/quickapp/cache",
    "/data/quickapp/app",
    "/data/app",
};

#define IPC_SHARED_COUNT (sizeof(k_shared_req_paths) / sizeof(k_shared_req_paths[0]))
#define IPC_ROOT_COUNT   (sizeof(k_quickapp_roots) / sizeof(k_quickapp_roots[0]))

/* -------------------------------------------------------------------------- */
/* Minimal Freestanding JSON Helpers                                          */
/* -------------------------------------------------------------------------- */

static int is_ws(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return (int)(c - '0');
    if (c >= 'a' && c <= 'f') return 10 + (int)(c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (int)(c - 'A');
    return -1;
}

static uint32_t skip_ws(const char *s, uint32_t pos, uint32_t len)
{
    while (pos < len && is_ws(s[pos])) pos++;
    return pos;
}

static int32_t encode_utf8(uint32_t cp, char *out, uint32_t pos, uint32_t cap)
{
    if (cp < 0x80u) {
        if (pos + 1u >= cap) return -1;
        out[pos++] = (char)cp;
    } else if (cp < 0x800u) {
        if (pos + 2u >= cap) return -1;
        out[pos++] = (char)(0xC0u | (cp >> 6));
        out[pos++] = (char)(0x80u | (cp & 0x3Fu));
    } else if (cp < 0x10000u) {
        if (pos + 3u >= cap) return -1;
        out[pos++] = (char)(0xE0u | (cp >> 12));
        out[pos++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[pos++] = (char)(0x80u | (cp & 0x3Fu));
    } else {
        if (pos + 4u >= cap) return -1;
        out[pos++] = (char)(0xF0u | (cp >> 18));
        out[pos++] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
        out[pos++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[pos++] = (char)(0x80u | (cp & 0x3Fu));
    }
    return (int32_t)pos;
}

/* Parses a JSON string starting at quote '"' into out (NUL-terminated). */
static int json_parse_string(const char *s, uint32_t len, uint32_t *io_pos,
                             char *out, uint32_t out_cap)
{
    uint32_t p = skip_ws(s, *io_pos, len);
    uint32_t o = 0u;
    if (p >= len || s[p] != '"' || out == 0 || out_cap == 0u) return -1;
    p++;
    while (p < len) {
        char c = s[p++];
        if (c == '"') {
            out[o] = '\0';
            *io_pos = p;
            return 0;
        }
        if (c == '\\') {
            char e;
            if (p >= len) return -1;
            e = s[p++];
            if (e == '"' || e == '\\' || e == '/') {
                if (o + 1u < out_cap) out[o++] = e;
            } else if (e == 'b') {
                if (o + 1u < out_cap) out[o++] = '\b';
            } else if (e == 'f') {
                if (o + 1u < out_cap) out[o++] = '\f';
            } else if (e == 'n') {
                if (o + 1u < out_cap) out[o++] = '\n';
            } else if (e == 'r') {
                if (o + 1u < out_cap) out[o++] = '\r';
            } else if (e == 't') {
                if (o + 1u < out_cap) out[o++] = '\t';
            } else if (e == 'u' && p + 4u <= len) {
                int h0 = hex_val(s[p]), h1 = hex_val(s[p + 1u]);
                int h2 = hex_val(s[p + 2u]), h3 = hex_val(s[p + 3u]);
                if (h0 >= 0 && h1 >= 0 && h2 >= 0 && h3 >= 0) {
                    uint32_t cp = (uint32_t)((h0 << 12) | (h1 << 8) | (h2 << 4) | h3);
                    int32_t next_o = encode_utf8(cp, out, o, out_cap);
                    if (next_o >= 0) o = (uint32_t)next_o;
                    p += 4u;
                } else {
                    return -1;
                }
            } else {
                return -1;
            }
        } else {
            if (o + 1u < out_cap) out[o++] = c;
        }
    }
    return -1;
}

static int json_skip_value(const char *s, uint32_t len, uint32_t *io_pos)
{
    uint32_t p = skip_ws(s, *io_pos, len);
    char tmp[8];
    if (p >= len) return -1;
    if (s[p] == '"') {
        return json_parse_string(s, len, &p, tmp, sizeof(tmp)) == 0
            ? ((*io_pos = p), 0) : -1;
    }
    if (s[p] == '{' || s[p] == '[') {
        uint32_t depth = 1u;
        p++;
        while (p < len && depth > 0u) {
            if (s[p] == '"') {
                if (json_parse_string(s, len, &p, tmp, sizeof(tmp)) != 0) return -1;
                continue;
            }
            if (s[p] == '{' || s[p] == '[') depth++;
            else if (s[p] == '}' || s[p] == ']') depth--;
            p++;
        }
        if (depth != 0u) return -1;
        *io_pos = p;
        return 0;
    }
    while (p < len && s[p] != ',' && s[p] != '}' && s[p] != ']' && !is_ws(s[p])) p++;
    *io_pos = p;
    return 0;
}

static int json_parse_u32(const char *s, uint32_t len, uint32_t *io_pos, uint32_t *out_val)
{
    uint32_t p = skip_ws(s, *io_pos, len);
    uint32_t v = 0u;
    int got = 0;
    if (p < len && s[p] == '"') {
        char num[16];
        uint32_t k = 0u;
        if (json_parse_string(s, len, &p, num, sizeof(num)) != 0) return -1;
        if (num[0] == '#') k = 1u;
        while (num[k] != '\0') {
            int d = hex_val(num[k]);
            if (d < 0) return -1;
            v = (v << 4) | (uint32_t)d;
            got = 1;
            k++;
        }
        if (!got) return -1;
        *out_val = v;
        *io_pos = p;
        return 0;
    }
    while (p < len && s[p] >= '0' && s[p] <= '9') {
        v = v * 10u + (uint32_t)(s[p] - '0');
        got = 1;
        p++;
    }
    if (!got) return -1;
    *out_val = v;
    *io_pos = p;
    return 0;
}

static int json_parse_bool(const char *s, uint32_t len, uint32_t *io_pos, uint8_t *out_val)
{
    uint32_t p = skip_ws(s, *io_pos, len);
    if (p + 4u <= len && s[p] == 't' && s[p + 1u] == 'r' &&
        s[p + 2u] == 'u' && s[p + 3u] == 'e') {
        *out_val = 1u;
        *io_pos = p + 4u;
        return 0;
    }
    if (p + 5u <= len && s[p] == 'f' && s[p + 1u] == 'a' &&
        s[p + 2u] == 'l' && s[p + 3u] == 's' && s[p + 4u] == 'e') {
        *out_val = 0u;
        *io_pos = p + 5u;
        return 0;
    }
    return -1;
}

/* -------------------------------------------------------------------------- */
/* Minimal ACK JSON Writer                                                    */
/* -------------------------------------------------------------------------- */

struct ack_writer {
    char *buf;
    uint32_t cap;
    uint32_t len;
};

static void aw_char(struct ack_writer *w, char c)
{
    if (w->len + 1u < w->cap) w->buf[w->len++] = c;
}

static void aw_raw(struct ack_writer *w, const char *s)
{
    uint32_t i = 0u;
    if (s == 0) return;
    while (s[i] != '\0') aw_char(w, s[i++]);
}

static void aw_u32(struct ack_writer *w, uint32_t v)
{
    char d[12];
    luminkit_u32_to_str(d, v);
    aw_raw(w, d);
}

static void aw_i32(struct ack_writer *w, int32_t v)
{
    if (v < 0) {
        aw_char(w, '-');
        aw_u32(w, (uint32_t)(-(v + 1)) + 1u);
    } else {
        aw_u32(w, (uint32_t)v);
    }
}

static void aw_jstr(struct ack_writer *w, const char *s)
{
    uint32_t i = 0u;
    aw_char(w, '"');
    if (s != 0) {
        while (s[i] != '\0') {
            char c = s[i++];
            if (c == '"' || c == '\\') {
                aw_char(w, '\\');
                aw_char(w, c);
            } else if ((uint8_t)c >= 0x20u) {
                aw_char(w, c);
            }
        }
    }
    aw_char(w, '"');
}

static void build_ack_basic(char *out, uint32_t cap,
                            const char *app_id, uint32_t seq,
                            int ok, int32_t code, int32_t id)
{
    struct ack_writer w;
    w.buf = out;
    w.cap = cap;
    w.len = 0u;
    aw_raw(&w, "{\"v\":1,\"appId\":");
    aw_jstr(&w, app_id != 0 ? app_id : "");
    aw_raw(&w, ",\"seq\":");
    aw_u32(&w, seq);
    aw_raw(&w, ",\"ok\":");
    aw_raw(&w, ok ? "true" : "false");
    aw_raw(&w, ",\"code\":");
    aw_i32(&w, code);
    aw_raw(&w, ",\"id\":");
    aw_i32(&w, id);
    aw_raw(&w, "}\n");
    out[w.len] = '\0';
}

/* -------------------------------------------------------------------------- */
/* Request Struct & Parser                                                    */
/* -------------------------------------------------------------------------- */

struct ipc_request {
    uint32_t version;
    uint32_t seq;
    char app_id[LUMINKIT_OWNER_ID_MAX];
    char app_name[LUMINKIT_TITLE_MAX];
    char op[32];
    /* payload fields */
    int32_t id;
    uint32_t has_id;
    char key[LUMINKIT_KEY_MAX];
    char title[LUMINKIT_TITLE_MAX];
    char body[LUMINKIT_BODY_MAX];
    char subtitle[LUMINKIT_SUBTITLE_MAX];
    char short_text[LUMINKIT_KEY_MAX];
    char hint_label[LUMINKIT_KEY_MAX];
    char hint_value[LUMINKIT_KEY_MAX];
    char icon_path[LUMINKIT_PATH_MAX];
    char small_icon_path[LUMINKIT_PATH_MAX];
    char kind[16];
    uint32_t accent_rgb;
    uint32_t has_accent;
    uint32_t progress;
    uint32_t has_progress;
    uint32_t priority;
    uint32_t trigger_sec;
    uint8_t vibrate;
    uint8_t replace_tag;
    uint8_t dry_run;
    uint8_t pad;
};

static void parse_payload_object(const char *s, uint32_t len, uint32_t *io_pos,
                                 struct ipc_request *r)
{
    uint32_t p = skip_ws(s, *io_pos, len);
    char k[32];
    if (p >= len || s[p] != '{') {
        (void)json_skip_value(s, len, io_pos);
        return;
    }
    p++;
    while (p < len) {
        p = skip_ws(s, p, len);
        if (p < len && s[p] == '}') { p++; break; }
        if (json_parse_string(s, len, &p, k, sizeof(k)) != 0) break;
        p = skip_ws(s, p, len);
        if (p >= len || s[p] != ':') break;
        p++;
        p = skip_ws(s, p, len);

        if (luminkit_str_eq(k, "id")) {
            uint32_t v = 0u;
            if (json_parse_u32(s, len, &p, &v) == 0) {
                r->id = (int32_t)v;
                r->has_id = 1u;
            }
        } else if (luminkit_str_eq(k, "tag") || luminkit_str_eq(k, "key") ||
                   luminkit_str_eq(k, "jobKey")) {
            (void)json_parse_string(s, len, &p, r->key, sizeof(r->key));
        } else if (luminkit_str_eq(k, "title")) {
            (void)json_parse_string(s, len, &p, r->title, sizeof(r->title));
        } else if (luminkit_str_eq(k, "body")) {
            (void)json_parse_string(s, len, &p, r->body, sizeof(r->body));
        } else if (luminkit_str_eq(k, "subtitle")) {
            (void)json_parse_string(s, len, &p, r->subtitle, sizeof(r->subtitle));
        } else if (luminkit_str_eq(k, "shortText")) {
            (void)json_parse_string(s, len, &p, r->short_text, sizeof(r->short_text));
        } else if (luminkit_str_eq(k, "hintLabel")) {
            (void)json_parse_string(s, len, &p, r->hint_label, sizeof(r->hint_label));
        } else if (luminkit_str_eq(k, "hintValue")) {
            (void)json_parse_string(s, len, &p, r->hint_value, sizeof(r->hint_value));
        } else if (luminkit_str_eq(k, "appName")) {
            (void)json_parse_string(s, len, &p, r->app_name, sizeof(r->app_name));
        } else if (luminkit_str_eq(k, "iconPath")) {
            (void)json_parse_string(s, len, &p, r->icon_path, sizeof(r->icon_path));
        } else if (luminkit_str_eq(k, "smallIconPath")) {
            (void)json_parse_string(s, len, &p, r->small_icon_path, sizeof(r->small_icon_path));
        } else if (luminkit_str_eq(k, "kind")) {
            (void)json_parse_string(s, len, &p, r->kind, sizeof(r->kind));
        } else if (luminkit_str_eq(k, "accentColor") || luminkit_str_eq(k, "accentRgb")) {
            if (json_parse_u32(s, len, &p, &r->accent_rgb) == 0) r->has_accent = 1u;
        } else if (luminkit_str_eq(k, "progress")) {
            if (json_parse_u32(s, len, &p, &r->progress) == 0) r->has_progress = 1u;
        } else if (luminkit_str_eq(k, "priority")) {
            (void)json_parse_u32(s, len, &p, &r->priority);
        } else if (luminkit_str_eq(k, "triggerEpochSec") || luminkit_str_eq(k, "atSec")) {
            (void)json_parse_u32(s, len, &p, &r->trigger_sec);
        } else if (luminkit_str_eq(k, "vibrate")) {
            (void)json_parse_bool(s, len, &p, &r->vibrate);
        } else if (luminkit_str_eq(k, "replaceTag")) {
            (void)json_parse_bool(s, len, &p, &r->replace_tag);
        } else if (luminkit_str_eq(k, "dryRun")) {
            (void)json_parse_bool(s, len, &p, &r->dry_run);
        } else {
            if (json_skip_value(s, len, &p) != 0) break;
        }
        p = skip_ws(s, p, len);
        if (p < len && s[p] == ',') p++;
    }
    *io_pos = p;
}

static int parse_request_json(const char *s, uint32_t len, struct ipc_request *r)
{
    uint32_t p = skip_ws(s, 0u, len);
    char k[32];
    canopus_memset(r, 0, sizeof(*r));
    r->replace_tag = 1u;
    if (p >= len || s[p] != '{') return -1;
    p++;
    while (p < len) {
        p = skip_ws(s, p, len);
        if (p < len && s[p] == '}') { p++; break; }
        if (json_parse_string(s, len, &p, k, sizeof(k)) != 0) return -1;
        p = skip_ws(s, p, len);
        if (p >= len || s[p] != ':') return -1;
        p++;
        p = skip_ws(s, p, len);

        if (luminkit_str_eq(k, "v")) {
            (void)json_parse_u32(s, len, &p, &r->version);
        } else if (luminkit_str_eq(k, "seq")) {
            if (json_parse_u32(s, len, &p, &r->seq) != 0) return -1;
        } else if (luminkit_str_eq(k, "appId")) {
            if (json_parse_string(s, len, &p, r->app_id, sizeof(r->app_id)) != 0) return -1;
        } else if (luminkit_str_eq(k, "appName")) {
            (void)json_parse_string(s, len, &p, r->app_name, sizeof(r->app_name));
        } else if (luminkit_str_eq(k, "op")) {
            if (json_parse_string(s, len, &p, r->op, sizeof(r->op)) != 0) return -1;
        } else if (luminkit_str_eq(k, "payload")) {
            parse_payload_object(s, len, &p, r);
        } else {
            if (json_skip_value(s, len, &p) != 0) return -1;
        }
        p = skip_ws(s, p, len);
        if (p < len && s[p] == ',') p++;
    }
    return (r->app_id[0] != '\0' && r->op[0] != '\0') ? 0 : -1;
}

static int dedup_check_and_record(const char *app_id, uint32_t seq)
{
    uint32_t i;
    int32_t free_idx = -1;
    if (seq == 0u) return 0; /* seq=0 always allowed for tests */
    for (i = 0u; i < LUMINKIT_IPC_MAX_MAILBOXES; i++) {
        if (s_dedup[i].used && luminkit_str_eq(s_dedup[i].app_id, app_id)) {
            if (s_dedup[i].last_seq == seq) return 1; /* duplicate */
            s_dedup[i].last_seq = seq;
            return 0;
        }
        if (!s_dedup[i].used && free_idx < 0) free_idx = (int32_t)i;
    }
    if (free_idx >= 0) {
        s_dedup[free_idx].used = 1u;
        s_dedup[free_idx].last_seq = seq;
        (void)luminkit_str_copy(s_dedup[free_idx].app_id,
                                sizeof(s_dedup[free_idx].app_id), app_id);
    }
    return 0;
}

/* -------------------------------------------------------------------------- */
/* Dispatch Parsed JSON Request into LuminKit Core Service                    */
/* -------------------------------------------------------------------------- */

int32_t luminkit_ipc_process_json(const char *json,
                                  uint32_t json_len,
                                  char *out_ack,
                                  uint32_t out_cap)
{
    struct ipc_request r;
    const struct luminkit_service_v1 *svc;
    uint32_t gen;
    int32_t rc = LUMINKIT_ERR_ARGUMENT;

    if (json == 0 || json_len == 0u || json_len > LUMINKIT_IPC_MAX_BYTES ||
        out_ack == 0 || out_cap < 64u) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (parse_request_json(json, json_len, &r) != 0) {
        build_ack_basic(out_ack, out_cap, "", 0u, 0, LUMINKIT_ERR_ARGUMENT, 0);
        return (int32_t)luminkit_str_len(out_ack, out_cap);
    }
    if (!luminkit_core_is_active()) {
        build_ack_basic(out_ack, out_cap, r.app_id, r.seq, 0, LUMINKIT_ERR_STATE, 0);
        return (int32_t)luminkit_str_len(out_ack, out_cap);
    }
    svc = luminkit_core_service();
    gen = luminkit_core_generation();

    if (luminkit_str_eq(r.op, "caps")) {
        struct luminkit_capabilities_v1 caps;
        canopus_memset(&caps, 0, sizeof(caps));
        caps.struct_size = sizeof(caps);
        rc = svc->query_caps(gen, &caps);
        if (rc == LUMINKIT_OK) {
            struct ack_writer w;
            w.buf = out_ack;
            w.cap = out_cap;
            w.len = 0u;
            aw_raw(&w, "{\"v\":1,\"appId\":");
            aw_jstr(&w, r.app_id);
            aw_raw(&w, ",\"seq\":");
            aw_u32(&w, r.seq);
            aw_raw(&w, ",\"ok\":true,\"code\":0,\"targetId\":");
            aw_jstr(&w, caps.target_id);
            aw_raw(&w, ",\"abiMajor\":");
            aw_u32(&w, caps.abi_major);
            aw_raw(&w, ",\"abiMinor\":");
            aw_u32(&w, caps.abi_minor);
            aw_raw(&w, ",\"notifyBackend\":");
            aw_u32(&w, caps.notify_backend);
            aw_raw(&w, ",\"islandBackend\":");
            aw_u32(&w, caps.island_backend);
            aw_raw(&w, "}\n");
            out_ack[w.len] = '\0';
            return (int32_t)w.len;
        }
    } else if (luminkit_str_eq(r.op, "notify.post")) {
        struct luminkit_notification_req_v1 nreq;
        canopus_memset(&nreq, 0, sizeof(nreq));
        nreq.struct_size = sizeof(nreq);
        nreq.owner_id = r.app_id;
        nreq.tag = (r.key[0] != '\0') ? r.key : 0;
        nreq.title = r.title;
        nreq.body = (r.body[0] != '\0') ? r.body : " ";
        nreq.icon_path = (r.icon_path[0] != '\0') ? r.icon_path : 0;
        nreq.priority = (r.priority <= LUMINKIT_NOTIFY_PRIORITY_URGENT)
            ? r.priority : LUMINKIT_NOTIFY_PRIORITY_DEFAULT;
        if (r.vibrate) nreq.flags |= LUMINKIT_NOTIFY_FLAG_VIBRATE;
        if (r.replace_tag) nreq.flags |= LUMINKIT_NOTIFY_FLAG_REPLACE_TAG;
        if (r.dry_run) nreq.flags |= LUMINKIT_NOTIFY_FLAG_DRY_RUN;
        rc = svc->notify_post(gen, &nreq);
    } else if (luminkit_str_eq(r.op, "notify.cancel")) {
        rc = r.has_id ? svc->notify_cancel(gen, r.id) : LUMINKIT_ERR_ARGUMENT;
    } else if (luminkit_str_eq(r.op, "notify.getQuota")) {
        struct luminkit_notification_quota_v1 q;
        canopus_memset(&q, 0, sizeof(q));
        q.struct_size = sizeof(q);
        rc = svc->notify_query_quota(gen, &q);
        if (rc == LUMINKIT_OK) {
            struct ack_writer w;
            w.buf = out_ack;
            w.cap = out_cap;
            w.len = 0u;
            aw_raw(&w, "{\"v\":1,\"appId\":");
            aw_jstr(&w, r.app_id);
            aw_raw(&w, ",\"seq\":");
            aw_u32(&w, r.seq);
            aw_raw(&w, ",\"ok\":true,\"code\":0,\"postedTotal\":");
            aw_u32(&w, q.posted_total);
            aw_raw(&w, ",\"activeTracked\":");
            aw_u32(&w, q.active_tracked);
            aw_raw(&w, ",\"maxTracked\":");
            aw_u32(&w, q.max_tracked);
            aw_raw(&w, "}\n");
            out_ack[w.len] = '\0';
            return (int32_t)w.len;
        }
    } else if (luminkit_str_eq(r.op, "island.publish")) {
        struct luminkit_island_desc_v1 desc;
        struct luminkit_island_ext_v1 ext;
        canopus_memset(&desc, 0, sizeof(desc));
        desc.struct_size = sizeof(desc);
        desc.owner_id = r.app_id;
        desc.island_key = (r.key[0] != '\0') ? r.key : "default";
        desc.title = r.title;
        desc.subtitle = (r.subtitle[0] != '\0') ? r.subtitle : ((r.body[0] != '\0') ? r.body : 0);
        desc.short_text = (r.short_text[0] != '\0') ? r.short_text : 0;
        desc.icon_path = (r.icon_path[0] != '\0') ? r.icon_path : 0;
        desc.template_kind = (r.has_progress) ? LUMINKIT_ISLAND_TPL_PROGRESS : LUMINKIT_ISLAND_TPL_PILL;
        desc.accent_rgb = r.accent_rgb;
        desc.progress_permille = (r.progress <= 1000u) ? r.progress : 1000u;
        desc.priority = r.priority;
        if (r.vibrate) desc.flags |= LUMINKIT_ISLAND_FLAG_VIBRATE;
        if (r.dry_run) desc.flags |= LUMINKIT_ISLAND_FLAG_DRY_RUN;

        canopus_memset(&ext, 0, sizeof(ext));
        ext.struct_size = sizeof(ext);
        ext.app_name = (r.app_name[0] != '\0') ? r.app_name : 0;
        ext.hint_label = (r.hint_label[0] != '\0') ? r.hint_label : 0;
        ext.hint_value = (r.hint_value[0] != '\0') ? r.hint_value : 0;
        ext.small_icon_path = (r.small_icon_path[0] != '\0') ? r.small_icon_path : 0;

        rc = svc->island_publish_ext(gen, &desc, &ext);
    } else if (luminkit_str_eq(r.op, "island.update")) {
        struct luminkit_island_update_v1 upd;
        canopus_memset(&upd, 0, sizeof(upd));
        upd.struct_size = sizeof(upd);
        upd.title = (r.title[0] != '\0') ? r.title : 0;
        upd.subtitle = (r.subtitle[0] != '\0') ? r.subtitle : ((r.body[0] != '\0') ? r.body : 0);
        upd.short_text = (r.short_text[0] != '\0') ? r.short_text : 0;
        upd.icon_path = (r.icon_path[0] != '\0') ? r.icon_path : 0;
        if (r.has_accent) {
            upd.accent_rgb = r.accent_rgb;
            upd.update_mask |= LUMINKIT_ISLAND_UPD_ACCENT;
        }
        if (r.has_progress) {
            upd.progress_permille = (r.progress <= 1000u) ? r.progress : 1000u;
            upd.update_mask |= LUMINKIT_ISLAND_UPD_PROGRESS;
        }
        rc = r.has_id ? svc->island_update(gen, r.id, &upd) : LUMINKIT_ERR_ARGUMENT;
    } else if (luminkit_str_eq(r.op, "island.dismiss")) {
        rc = r.has_id ? svc->island_dismiss(gen, r.id) : LUMINKIT_ERR_ARGUMENT;
    } else if (luminkit_str_eq(r.op, "sched.set")) {
        struct luminkit_sched_job_v1 job;
        canopus_memset(&job, 0, sizeof(job));
        job.struct_size = sizeof(job);
        job.owner_id = r.app_id;
        job.job_key = (r.key[0] != '\0') ? r.key : "default";
        job.kind = (luminkit_str_eq(r.kind, "island") || luminkit_str_eq(r.kind, "focus"))
            ? LUMINKIT_SCHED_KIND_ISLAND : LUMINKIT_SCHED_KIND_NOTIFY;
        job.trigger_epoch_sec = r.trigger_sec;
        job.title = r.title;
        job.body = (r.body[0] != '\0') ? r.body : ((r.subtitle[0] != '\0') ? r.subtitle : 0);
        job.short_text = (r.short_text[0] != '\0') ? r.short_text : 0;
        job.app_name = (r.app_name[0] != '\0') ? r.app_name : 0;
        job.hint_label = (r.hint_label[0] != '\0') ? r.hint_label : 0;
        job.hint_value = (r.hint_value[0] != '\0') ? r.hint_value : 0;
        job.icon_path = (r.icon_path[0] != '\0') ? r.icon_path : 0;
        job.small_icon_path = (r.small_icon_path[0] != '\0') ? r.small_icon_path : 0;
        job.accent_rgb = r.accent_rgb;
        job.priority = r.priority;
        if (job.kind == LUMINKIT_SCHED_KIND_NOTIFY) {
            if (r.vibrate) job.flags |= LUMINKIT_NOTIFY_FLAG_VIBRATE;
            if (r.replace_tag) job.flags |= LUMINKIT_NOTIFY_FLAG_REPLACE_TAG;
            if (r.dry_run) job.flags |= LUMINKIT_NOTIFY_FLAG_DRY_RUN;
        } else {
            if (r.vibrate) job.flags |= LUMINKIT_ISLAND_FLAG_VIBRATE;
            if (r.dry_run) job.flags |= LUMINKIT_ISLAND_FLAG_DRY_RUN;
        }
        rc = svc->sched_upsert(gen, &job);
    } else if (luminkit_str_eq(r.op, "sched.cancel")) {
        rc = (r.key[0] != '\0')
            ? svc->sched_cancel(gen, r.app_id, r.key)
            : svc->sched_clear_owner(gen, r.app_id);
    } else {
        rc = LUMINKIT_ERR_UNSUPPORTED;
    }

    if (rc >= 0) {
        build_ack_basic(out_ack, out_cap, r.app_id, r.seq, 1, 0, rc);
    } else {
        build_ack_basic(out_ack, out_cap, r.app_id, r.seq, 0, rc, 0);
    }
    return (int32_t)luminkit_str_len(out_ack, out_cap);
}

/* -------------------------------------------------------------------------- */
/* Mailbox Discovery & Layered Polling                                        */
/* -------------------------------------------------------------------------- */

static int join_path2(char *out, uint32_t cap, const char *a, const char *b)
{
    uint32_t p = 0u;
    uint32_t i = 0u;
    while (a[i] != '\0') {
        if (p + 1u >= cap) return -1;
        out[p++] = a[i++];
    }
    if (p > 0u && out[p - 1u] != '/') {
        if (p + 1u >= cap) return -1;
        out[p++] = '/';
    }
    i = 0u;
    while (b[i] != '\0') {
        if (p + 1u >= cap) return -1;
        out[p++] = b[i++];
    }
    out[p] = '\0';
    return 0;
}

static void derive_ack_path(char *out, uint32_t cap, const char *req_path)
{
    uint32_t i = 0u;
    uint32_t cut = 0u;
    while (req_path[i] != '\0') {
        if (req_path[i] == '/') cut = i;
        i++;
    }
    if (cut == 0u) {
        (void)luminkit_str_copy(out, cap, LUMINKIT_IPC_ACK_FILENAME);
        return;
    }
    for (i = 0u; i < cut && i + 1u < cap; i++) out[i] = req_path[i];
    out[i] = '\0';
    (void)join_path2(out, cap, out, LUMINKIT_IPC_ACK_FILENAME);
}

static void track_mailbox(const char *req_path)
{
    uint32_t i;
    int32_t free_idx = -1;
    if (req_path == 0 || req_path[0] == '\0') return;
    for (i = 0u; i < LUMINKIT_IPC_MAX_MAILBOXES; i++) {
        if (s_ipc.boxes[i].used && luminkit_str_eq(s_ipc.boxes[i].req_path, req_path)) {
            return;
        }
        if (!s_ipc.boxes[i].used && free_idx < 0) free_idx = (int32_t)i;
    }
    if (free_idx < 0) return;
    canopus_memset(&s_ipc.boxes[free_idx], 0, sizeof(s_ipc.boxes[free_idx]));
    s_ipc.boxes[free_idx].used = 1u;
    (void)luminkit_str_copy(s_ipc.boxes[free_idx].req_path,
                            sizeof(s_ipc.boxes[free_idx].req_path), req_path);
    derive_ack_path(s_ipc.boxes[free_idx].ack_path,
                    sizeof(s_ipc.boxes[free_idx].ack_path), req_path);
}

static void discover_mailboxes(const struct canopus_context_v1 *ctx)
{
    uint32_t i;
    struct canopus_fs_stat st;

    for (i = 0u; i < IPC_SHARED_COUNT; i++) {
        track_mailbox(k_shared_req_paths[i]);
    }
    if (ctx == 0 || ctx->fs == 0 || ctx->fs->opendir == 0 ||
        ctx->fs->readdir == 0 || ctx->fs->closedir == 0) {
        return;
    }

    for (i = 0u; i < IPC_ROOT_COUNT; i++) {
        void *dir = ctx->fs->opendir(ctx, k_quickapp_roots[i]);
        struct canopus_fs_dirent ent;
        if (dir == 0) continue;
        while (ctx->fs->readdir(ctx, dir, &ent) == 0) {
            char sub[LUMINKIT_PATH_MAX];
            char cand[LUMINKIT_PATH_MAX];
            if (ent.name[0] == '.' || ent.name[0] == '\0') continue;
            if (join_path2(sub, sizeof(sub), k_quickapp_roots[i], ent.name) != 0) continue;
            /* Direct sandbox mapping (e.g. Band 9 Pro 3.1.190 internal://files|cache
             * -> /data/quickapp/files|cache/<pkg>/<name>, 0x0C3D70F0..0x0C3D71D2). */
            if (join_path2(cand, sizeof(cand), sub, LUMINKIT_IPC_REQ_FILENAME) == 0 &&
                ctx->fs->stat != 0 && ctx->fs->stat(ctx, cand, &st) == 0) {
                track_mailbox(cand);
            }
            /* Nested files/ mapping (HyperOS 3/4 / Band 11). */
            if (join_path2(cand, sizeof(cand), sub, "files/" LUMINKIT_IPC_REQ_FILENAME) == 0 &&
                ctx->fs->stat != 0 && ctx->fs->stat(ctx, cand, &st) == 0) {
                track_mailbox(cand);
            }
        }
        (void)ctx->fs->closedir(ctx, dir);
    }

    {
        void *dir = ctx->fs->opendir(ctx, "/data/files/luminkit_ipc");
        struct canopus_fs_dirent ent;
        if (dir != 0) {
            while (ctx->fs->readdir(ctx, dir, &ent) == 0) {
                char cand[LUMINKIT_PATH_MAX];
                uint32_t n = luminkit_str_len(ent.name, sizeof(ent.name));
                if (ent.name[0] == '.' || n < 6u) continue;
                if (ent.name[n - 5u] != '.' || ent.name[n - 4u] != 'j' ||
                    ent.name[n - 3u] != 's' || ent.name[n - 2u] != 'o' ||
                    ent.name[n - 1u] != 'n') continue;
                if (join_path2(cand, sizeof(cand), "/data/files/luminkit_ipc", ent.name) == 0) {
                    track_mailbox(cand);
                }
            }
            (void)ctx->fs->closedir(ctx, dir);
        }
    }
}

static void write_ack_file(const struct canopus_context_v1 *ctx,
                           const char *ack_path,
                           const char *buf,
                           uint32_t len)
{
    int32_t fd;
    if (ctx == 0 || ctx->fs == 0 || ctx->fs->open == 0 ||
        ctx->fs->write == 0 || ctx->fs->close == 0) {
        return;
    }
    fd = ctx->fs->open(ctx, ack_path, CANOPUS_FS_WRITE | CANOPUS_FS_CREATE | CANOPUS_FS_TRUNC);
    if (fd < 0) return;
    (void)ctx->fs->write(ctx, fd, buf, len);
    (void)ctx->fs->close(ctx, fd);
}

static uint32_t ipc_fnv1a32(const char *buf, uint32_t len)
{
    uint32_t h = UINT32_C(2166136261);
    uint32_t i;
    for (i = 0u; i < len; i++) {
        h ^= (uint8_t)buf[i];
        h *= UINT32_C(16777619);
    }
    return h;
}

static void poll_one_mailbox(const struct canopus_context_v1 *ctx,
                             struct ipc_mailbox_slot *box)
{
    struct canopus_fs_stat st;
    int32_t fd;
    int32_t n;
    int32_t ack_len;
    uint32_t read_cap;
    uint32_t digest;
    struct ipc_request peek;

    canopus_memset(&st, 0, sizeof(st));
    if (ctx->fs->stat != 0) {
        if (ctx->fs->stat(ctx, box->req_path, &st) != 0) {
            return;
        }
        if (st.size > LUMINKIT_IPC_MAX_BYTES) return;
        if (st.size > 0u && st.mtime != 0u &&
            st.size == box->last_size && st.mtime == box->last_mtime) {
            return;
        }
    }

    read_cap = (st.size > 0u) ? st.size : LUMINKIT_IPC_MAX_BYTES;
    fd = ctx->fs->open(ctx, box->req_path, CANOPUS_FS_READ);
    if (fd < 0) return;
    n = ctx->fs->read(ctx, fd, s_ipc.rx_buf, read_cap);
    (void)ctx->fs->close(ctx, fd);
    if (n <= 0) return;
    s_ipc.rx_buf[n] = '\0';

    digest = ipc_fnv1a32(s_ipc.rx_buf, (uint32_t)n);
    if ((st.size == 0u || st.mtime == 0u) &&
        (uint32_t)n == box->last_size && digest == box->last_hash) {
        return;
    }

    box->last_size = (st.size > 0u) ? st.size : (uint32_t)n;
    box->last_mtime = st.mtime;
    box->last_hash = digest;

    /* Check (appId, seq) deduplication before dispatching. */
    if (parse_request_json(s_ipc.rx_buf, (uint32_t)n, &peek) == 0) {
        if (dedup_check_and_record(peek.app_id, peek.seq)) {
            return;
        }
    }

    ack_len = luminkit_ipc_process_json(s_ipc.rx_buf, (uint32_t)n,
                                        s_ipc.tx_buf, (uint32_t)sizeof(s_ipc.tx_buf));
    if (ack_len > 0) {
        write_ack_file(ctx, box->ack_path, s_ipc.tx_buf, (uint32_t)ack_len);
    }
}

void luminkit_ipc_mailbox_poll(const struct canopus_context_v1 *ctx,
                               uint32_t now_utc_sec,
                               int force_discover)
{
    uint32_t i;
    if (now_utc_sec != 0u) {
        (void)luminkit_core_sched_tick(now_utc_sec);
    }
    if (ctx == 0 || !canopus_services_has(ctx, CANOPUS_SVC_FS, 1) ||
        ctx->fs == 0 || ctx->fs->open == 0 || ctx->fs->read == 0 || ctx->fs->close == 0) {
        return;
    }
    if (force_discover) {
        discover_mailboxes(ctx);
    }
    for (i = 0u; i < LUMINKIT_IPC_MAX_MAILBOXES; i++) {
        if (s_ipc.boxes[i].used) {
            poll_one_mailbox(ctx, &s_ipc.boxes[i]);
        }
    }
}

static void ipc_timer_cb(const struct canopus_context_v1 *ctx,
                         int32_t timer_id,
                         void *user_data)
{
    int do_discover = 0;
    uint32_t now_sec;
    (void)timer_id;
    (void)user_data;
    if (!s_ipc.running) return;
    s_ipc.elapsed_ms += LUMINKIT_IPC_FAST_POLL_MS;
    if (s_ipc.elapsed_ms >= LUMINKIT_IPC_DISCOVER_MS) {
        s_ipc.elapsed_ms = 0u;
        do_discover = 1;
    }
    now_sec = luminkit_core_read_wall_sec();
    luminkit_ipc_mailbox_poll(ctx, now_sec, do_discover);
}

int32_t luminkit_ipc_mailbox_start(const struct canopus_context_v1 *ctx)
{
    canopus_memset(&s_ipc, 0, sizeof(s_ipc));
    canopus_memset(s_dedup, 0, sizeof(s_dedup));
    s_ipc.ctx = ctx;
    s_ipc.timer_id = -1;
    s_ipc.running = 1u;

    /* Run initial discovery immediately on activation. */
    discover_mailboxes(ctx);

    if (ctx != 0 && canopus_services_has(ctx, CANOPUS_SVC_TIME, 1) &&
        ctx->time != 0 && ctx->time->timer_create != 0 && ctx->time->timer_start != 0) {
        int32_t tid = ctx->time->timer_create(ctx, LUMINKIT_IPC_FAST_POLL_MS,
                                              1, ipc_timer_cb, 0);
        if (tid >= 0) {
            if (ctx->time->timer_set_background != 0) {
                (void)ctx->time->timer_set_background(ctx, tid, 1);
            }
            if (ctx->time->timer_start(ctx, tid) == CANOPUS_SVC_OK) {
                s_ipc.timer_id = tid;
            } else if (ctx->time->timer_destroy != 0) {
                (void)ctx->time->timer_destroy(ctx, tid);
            }
        }
    }

    /* Service any pre-existing mailbox request or due job immediately. */
    luminkit_ipc_mailbox_poll(ctx, luminkit_core_read_wall_sec(), 0);
    return LUMINKIT_OK;
}

void luminkit_ipc_mailbox_stop(const struct canopus_context_v1 *ctx)
{
    s_ipc.running = 0u;
    if (s_ipc.timer_id >= 0 && ctx != 0 &&
        canopus_services_has(ctx, CANOPUS_SVC_TIME, 1) && ctx->time != 0) {
        if (ctx->time->timer_stop != 0) {
            (void)ctx->time->timer_stop(ctx, s_ipc.timer_id);
        }
        if (ctx->time->timer_destroy != 0) {
            (void)ctx->time->timer_destroy(ctx, s_ipc.timer_id);
        }
        s_ipc.timer_id = -1;
    }
    canopus_memset(&s_ipc, 0, sizeof(s_ipc));
    s_ipc.timer_id = -1;
}

#ifdef LUMINKIT_HOST_TEST
void luminkit_ipc_host_reset(void)
{
    canopus_memset(&s_ipc, 0, sizeof(s_ipc));
    canopus_memset(s_dedup, 0, sizeof(s_dedup));
    s_ipc.timer_id = -1;
}
#endif
