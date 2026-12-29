/*
 * targets/common/q66_widget.inc
 *
 * Shared Band 11 (q66, 212x520) native Widget Page engine injected into
 * `com.xiaomi.miwear.home`'s circular `lvx_tileview` (`s_home_tileview`).
 * Included after `q66_quick_tile.inc` by exact-target adapters (4.100.211
 * and 4.100.230) after defining:
 *   - Q66_HOME_TV_ADDR (exact SRAM pointer slot for s_home_tileview)
 *
 * Design invariants:
 *   - Circular tileview order: `pages[0]` stays Watchface and
 *     `pages[page_count - 1]` stays Control Center (1 swipe right from
 *     Watchface). LuminKit inserts its heap-allocated `page_desc` at
 *     `pages[1]` (1 swipe left from Watchface) only while `active_idx == 0`
 *     and tileview flag `(+0x8d & 1) != 0`, using only allowlisted LVGL/heap
 *     entry points (no non-allowlisted flash addresses).
 *   - Always hides LVGL objects before `FW_LV_OBJECT_DELETE` per Band 11
 *     dirty-rect invalidation rules.
 */
#if !defined(Q66_HOME_TV_ADDR)
#error "q66_widget.inc requires Q66_HOME_TV_ADDR"
#endif

#define Q66_TV_LV_PCT_100      ((int32_t)0x20000064u)
#define Q66_TV_FLAG_SCROLLABLE UINT32_C(16)
#define Q66_TV_MAX_RIGHT_SLOTS 16

#define Q66_LV_ALIGN_TOP_LEFT  UINT32_C(1)
#define Q66_TEXT_ALIGN_LEFT    UINT32_C(1)
#define Q66_STYLE_PAD_TOP      UINT32_C(16)
#define Q66_STYLE_PAD_BOTTOM   UINT32_C(17)
#define Q66_STYLE_PAD_LEFT     UINT32_C(18)
#define Q66_STYLE_PAD_RIGHT    UINT32_C(19)

#define Q66_COLOR_WIDGET_BG    UINT32_C(0x00222222)
#define Q66_COLOR_WIDGET_HDR   UINT32_C(0x008FA3BF)
#define Q66_COLOR_WIDGET_SUB   UINT32_C(0x00A8B3C5)
#define Q66_COLOR_WIDGET_VAL   UINT32_C(0x007FB3FF)
#define Q66_COLOR_ACCENT_CARD  UINT32_C(0x00277AF7)
#define Q66_COLOR_ACCENT_MET   UINT32_C(0x0018B87A)
#define Q66_COLOR_ACCENT_LIST  UINT32_C(0x00E68A00)
#define Q66_COLOR_ACCENT_CUST  UINT32_C(0x009B59B6)

struct q66_tv_page_desc {
    void (*on_create)(void *page_obj, void *user_data);
    void (*on_destroy)(void *page_obj, void *user_data);
    void (*on_active)(void *page_obj, void *user_data, int32_t active);
    void (*on_unused)(void *page_obj, void *user_data);
    void (*on_free)(void *page_handle, void *user_data);
    void *user_data;
    void *page_obj;
    uint32_t state;
};

struct q66_widget_entry {
    uint8_t used;
    uint8_t has_icon;
    uint8_t has_action;
    uint8_t reserved;
    int32_t widget_id;
    uint32_t size_class;
    uint32_t layout_kind;
    uint32_t flags;
    char title[LUMINKIT_TITLE_MAX];
    char subtitle[LUMINKIT_SUBTITLE_MAX];
    char icon_path[LUMINKIT_PATH_MAX];
    char payload_text[LUMINKIT_PAYLOAD_MAX + 1u];
    void *card_obj;
    void *accent_obj;
    void *img_obj;
    void *title_obj;
    void *sub_obj;
    void *val_obj;
};

static struct {
    uint8_t active;
    uint8_t struct_dirty;
    uint8_t visual_dirty;
    uint8_t last_hidden;
    void *mounted_tv;
    void *page_handle;
    void *page_obj;
    void *lk_deck;
    struct q66_widget_entry widgets[LUMINKIT_MAX_WIDGETS];
} s_q66_w;

static void q66_widget_copy_payload(char *dst, uint32_t cap,
                                    const void *payload, uint32_t len)
{
    const uint8_t *src = (const uint8_t *)payload;
    uint32_t out = 0u;
    uint32_t i;

    if (dst == 0 || cap == 0u) return;
    dst[0] = '\0';
    if (src == 0 || len == 0u || src[0] == 0u) return;

    for (i = 0u; i < len && out + 1u < cap; i++) {
        uint8_t ch = src[i];
        if (ch == 0u) break;
        if (ch < 0x20u && ch != '\n' && ch != '\t') continue;
        dst[out++] = (ch == '\t') ? ' ' : (char)ch;
    }
    dst[out] = '\0';
}

static uint32_t q66_widget_accent_color(uint32_t layout_kind)
{
    switch (layout_kind) {
    case LUMINKIT_WIDGET_LAYOUT_METRIC: return Q66_COLOR_ACCENT_MET;
    case LUMINKIT_WIDGET_LAYOUT_LIST:   return Q66_COLOR_ACCENT_LIST;
    case LUMINKIT_WIDGET_LAYOUT_CUSTOM: return Q66_COLOR_ACCENT_CUST;
    default:                            return Q66_COLOR_ACCENT_CARD;
    }
}

static int32_t q66_widget_card_height(uint32_t size_class)
{
    switch (size_class) {
    case LUMINKIT_WIDGET_SIZE_COMPACT: return 104;
    case LUMINKIT_WIDGET_SIZE_LARGE:   return 196;
    default:                           return 144;
    }
}

static void q66_widget_clear_refs(void)
{
    uint32_t i;
    s_q66_w.lk_deck = 0;
    s_q66_w.last_hidden = 0u;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        s_q66_w.widgets[i].card_obj = 0;
        s_q66_w.widgets[i].accent_obj = 0;
        s_q66_w.widgets[i].img_obj = 0;
        s_q66_w.widgets[i].title_obj = 0;
        s_q66_w.widgets[i].sub_obj = 0;
        s_q66_w.widgets[i].val_obj = 0;
    }
}

static void q66_widget_apply_visual(struct q66_widget_entry *e)
{
    if (e == 0 || !e->used || e->card_obj == 0) return;

    if (e->accent_obj != 0) {
        q66_style_set(e->accent_obj, Q66_STYLE_BG_COLOR,
                      q66_widget_accent_color(e->layout_kind));
    }
    if (e->title_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
            e->title_obj, e->title);
    }
    if (e->sub_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
            e->sub_obj, e->subtitle);
    }
    if (e->val_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
            e->val_obj, e->payload_text);
    }
    if (e->img_obj != 0 && e->icon_path[0] != '\0') {
        ((void (*)(void *, const void *))(uintptr_t)FW_LV_IMAGE_SET_SRC)(
            e->img_obj, e->icon_path);
    }
}

static void q66_widget_sync_visuals_now(void)
{
    uint32_t i;
    if (s_q66_w.lk_deck == 0) return;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_q66_w.widgets[i].used && s_q66_w.widgets[i].card_obj != 0) {
            q66_widget_apply_visual(&s_q66_w.widgets[i]);
        }
    }
    s_q66_w.visual_dirty = 0u;
}

static void q66_on_deck_delete(void *event)
{
    (void)event;
    q66_widget_clear_refs();
    s_q66_w.struct_dirty = 1u;
}

static void q66_on_widget_event(void *event)
{
    uint32_t code;
    void *ud;
    int32_t widget_id;

    if (!s_q66_w.active || event == 0) return;
    code = (uint32_t)(*(const uint16_t *)((const uint8_t *)event + 8u)) & 0x7FFFu;
    ud = *(void *const *)((const uint8_t *)event + 12u);
    widget_id = (int32_t)(intptr_t)ud;
    if (widget_id <= 0) return;

    if (code == Q66_LV_EVT_SHORT_CLICKED) {
        (void)luminkit_core_dispatch_widget_action(widget_id, LUMINKIT_WIDGET_ACTION_CLICK);
        q66_widget_sync_visuals_now();
    } else if (code == Q66_LV_EVT_LONG_PRESSED) {
        (void)luminkit_core_dispatch_widget_action(widget_id, LUMINKIT_WIDGET_ACTION_LONG_PRESS);
        q66_widget_sync_visuals_now();
    }
}

static uint32_t q66_count_widgets(void)
{
    uint32_t i;
    uint32_t n = 0u;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_q66_w.widgets[i].used) n++;
    }
    return n;
}

static void q66_unmount_deck_if_alive(void *current_page_obj)
{
    if (s_q66_w.lk_deck != 0 && s_q66_w.page_obj == current_page_obj &&
        current_page_obj != 0) {
        void *deck = s_q66_w.lk_deck;
        q66_widget_clear_refs();
        q66_obj_delete(deck);
        ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(current_page_obj);
    } else {
        q66_widget_clear_refs();
    }
}

static void q66_mount_deck(void *page_obj)
{
    uint32_t count;
    uint32_t i;
    int32_t y_off = 56;
    void *deck;
    void *hdr;

    count = q66_count_widgets();
    if (page_obj == 0 || count == 0u || !luminkit_core_widget_enabled()) {
        return;
    }

    deck = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(page_obj);
    if (deck == 0) return;

    ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(deck);
    q66_set_size(deck, 212, 520);
    q66_align_to(deck, page_obj, Q66_LV_ALIGN_TOP_LEFT, 0, 0);
    q66_style_set(deck, Q66_STYLE_BG_OPA, 0u);
    q66_style_set(deck, Q66_STYLE_BORDER_WIDTH, 0u);
    q66_style_set(deck, Q66_STYLE_PAD_TOP, 0u);
    q66_style_set(deck, Q66_STYLE_PAD_BOTTOM, 24u);
    q66_style_set(deck, Q66_STYLE_PAD_LEFT, 0u);
    q66_style_set(deck, Q66_STYLE_PAD_RIGHT, 0u);
    q66_add_event(deck, q66_on_deck_delete, Q66_LV_EVT_DELETE, 0);

    hdr = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(deck);
    if (hdr != 0) {
        ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
             FW_LVX_STYLE_APPLY)(hdr,
                                 (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_24,
                                 255u, 0u);
        q66_style_set(hdr, Q66_STYLE_TEXT_COLOR, Q66_COLOR_WIDGET_HDR);
        q66_style_set(hdr, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_CENTER);
        q66_set_size(hdr, 196, 30);
        ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(hdr, "LuminKit");
        q66_align_to(hdr, deck, Q66_LV_ALIGN_TOP_MID, 0, 20);
    }

    s_q66_w.lk_deck = deck;

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        struct q66_widget_entry *e = &s_q66_w.widgets[i];
        int32_t card_h;
        int32_t text_x;
        int32_t text_w;
        void *card;
        void *accent;
        void *lbl;

        if (!e->used) continue;

        card_h = q66_widget_card_height(e->size_class);
        card = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(deck);
        if (card == 0) continue;

        ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(card);
        q66_clear_flag(card, Q66_LV_FLAG_SCROLLABLE);
        q66_set_size(card, 196, card_h);
        q66_align_to(card, deck, Q66_LV_ALIGN_TOP_MID, 0, y_off);
        q66_style_set(card, Q66_STYLE_BG_COLOR, Q66_COLOR_WIDGET_BG);
        q66_style_set(card, Q66_STYLE_BG_OPA, 255u);
        q66_style_set(card, Q66_STYLE_RADIUS,
                      e->size_class == LUMINKIT_WIDGET_SIZE_COMPACT ? 24u : 28u);
        q66_style_set(card, Q66_STYLE_CLIP_CORNER, 1u);
        q66_style_set(card, Q66_STYLE_BORDER_WIDTH, 0u);

        if ((e->flags & LUMINKIT_WIDGET_FLAG_INTERACTIVE) != 0u || e->has_action != 0u) {
            q66_add_flag(card, Q66_LV_FLAG_CLICKABLE);
            q66_add_event(card, q66_on_widget_event, Q66_LV_EVT_SHORT_CLICKED,
                          (void *)(intptr_t)e->widget_id);
            q66_add_event(card, q66_on_widget_event, Q66_LV_EVT_LONG_PRESSED,
                          (void *)(intptr_t)e->widget_id);
        }

        accent = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(card);
        if (accent != 0) {
            ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(accent);
            q66_clear_flag(accent, Q66_LV_FLAG_SCROLLABLE);
            q66_set_size(accent, 6, card_h - 28);
            q66_align_to(accent, card, Q66_LV_ALIGN_TOP_LEFT, 10, 14);
            q66_style_set(accent, Q66_STYLE_RADIUS, 3u);
            q66_style_set(accent, Q66_STYLE_BG_OPA, 255u);
            q66_style_set(accent, Q66_STYLE_BORDER_WIDTH, 0u);
        }

        e->card_obj = card;
        e->accent_obj = accent;
        e->img_obj = 0;
        e->title_obj = 0;
        e->sub_obj = 0;
        e->val_obj = 0;
        e->has_icon = (e->icon_path[0] != '\0') ? 1u : 0u;

        text_x = 24;
        text_w = 162;
        if (e->has_icon) {
            void *img = ((void *(*)(void *))(uintptr_t)FW_LV_IMAGE_CREATE)(card);
            if (img != 0) {
                q66_align_to(img, card, Q66_LV_ALIGN_TOP_LEFT, 22, 14);
                e->img_obj = img;
                text_x = 64;
                text_w = 122;
            }
        }

        lbl = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(card);
        if (lbl != 0) {
            ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                 FW_LVX_STYLE_APPLY)(lbl,
                                     (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_28,
                                     255u, 0u);
            ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_LABEL_LONG_MODE)(lbl, 0u);
            q66_style_set(lbl, Q66_STYLE_TEXT_COLOR, Q66_COLOR_TEXT_MAIN);
            q66_style_set(lbl, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_LEFT);
            q66_set_size(lbl, text_w, 34);
            q66_align_to(lbl, card, Q66_LV_ALIGN_TOP_LEFT, text_x, 12);
            e->title_obj = lbl;
        }

        {
            void *sub = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(card);
            if (sub != 0) {
                ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                     FW_LVX_STYLE_APPLY)(sub,
                                         (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_24,
                                         255u, 0u);
                ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_LABEL_LONG_MODE)(sub, 0u);
                q66_style_set(sub, Q66_STYLE_TEXT_COLOR, Q66_COLOR_WIDGET_SUB);
                q66_style_set(sub, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_LEFT);
                q66_set_size(sub, text_w, 28);
                q66_align_to(sub, card, Q66_LV_ALIGN_TOP_LEFT, text_x,
                             e->size_class == LUMINKIT_WIDGET_SIZE_COMPACT ? 44 : 48);
                e->sub_obj = sub;
            }
        }

        {
            void *val = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(card);
            if (val != 0) {
                uintptr_t font_style = (e->layout_kind == LUMINKIT_WIDGET_LAYOUT_METRIC)
                    ? (uintptr_t)FW_STYLE_MISANS_MEDIUM_28
                    : (uintptr_t)FW_STYLE_MISANS_MEDIUM_24;
                ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                     FW_LVX_STYLE_APPLY)(val, (const void *)font_style, 255u, 0u);
                ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_LABEL_LONG_MODE)(val, 0u);
                q66_style_set(val, Q66_STYLE_TEXT_COLOR,
                              e->layout_kind == LUMINKIT_WIDGET_LAYOUT_METRIC
                                  ? Q66_COLOR_WIDGET_VAL : Q66_COLOR_TEXT_MAIN);
                q66_style_set(val, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_LEFT);
                q66_set_size(val, text_w, 34);
                q66_align_to(val, card, Q66_LV_ALIGN_TOP_LEFT, text_x,
                             e->size_class == LUMINKIT_WIDGET_SIZE_COMPACT ? 72 : 94);
                e->val_obj = val;
            }
        }

        q66_widget_apply_visual(e);
        y_off += card_h + 12;
    }

    ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(page_obj);
    s_q66_w.struct_dirty = 0u;
    s_q66_w.visual_dirty = 0u;
}

static void q66_widget_page_on_create(void *page_obj, void *user_data)
{
    (void)user_data;
    if (!s_q66_w.active) return;
    s_q66_w.page_obj = page_obj;
    q66_widget_clear_refs();
    s_q66_w.struct_dirty = 0u;
    if (q66_count_widgets() > 0u && luminkit_core_widget_enabled()) {
        q66_mount_deck(page_obj);
    }
}

static void q66_widget_page_on_destroy(void *page_obj, void *user_data)
{
    (void)user_data;
    if (s_q66_w.page_obj == page_obj) {
        q66_widget_clear_refs();
        s_q66_w.page_obj = 0;
        s_q66_w.struct_dirty = 1u;
    }
}

static void q66_widget_page_on_active(void *page_obj, void *user_data, int32_t active)
{
    (void)page_obj;
    (void)user_data;
    if (active && s_q66_w.active && s_q66_w.visual_dirty) {
        q66_widget_sync_visuals_now();
    }
}

static void q66_tv_clean_view_slot(void *view_slot)
{
    uint32_t iter;
    if (view_slot == 0) return;

    for (iter = 0u; iter < 256u; iter++) {
        void *spec = *(void *volatile *)((uintptr_t)view_slot + 0x08u);
        uint16_t cnt;
        void **children;
        if (spec == 0) break;
        cnt = *(volatile uint16_t *)((uintptr_t)spec + 0x30u);
        if (cnt == 0u) break;
        children = *(void **volatile *)spec;
        if (children == 0 || children[0] == 0) break;
        q66_obj_delete(children[0]);
    }

    ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(view_slot);
    q66_clear_flag(view_slot, Q66_TV_FLAG_SCROLLABLE);
    q66_set_size(view_slot, Q66_TV_LV_PCT_100, Q66_TV_LV_PCT_100);
}

static void q66_tv_detach_page(struct q66_tv_page_desc *d)
{
    void *obj;
    if (d == 0 || d->page_obj == 0) return;
    obj = d->page_obj;
    if ((d->state & 1u) != 0u && d->on_active != 0) {
        d->on_active(obj, d->user_data, 0);
        d->state &= ~1u;
    }
    if (d->on_destroy != 0) {
        d->on_destroy(obj, d->user_data);
    }
    *(void *volatile *)((uintptr_t)obj + 0x34u) = 0;
    q66_tv_clean_view_slot(obj);
    d->page_obj = 0;
    d->state = 0u;
}

static void q66_tv_attach_page(struct q66_tv_page_desc *d, void *view_slot)
{
    if (d == 0 || view_slot == 0 || d->on_create == 0) return;
    d->on_create(view_slot, d->user_data);
    d->page_obj = view_slot;
    *(void *volatile *)((uintptr_t)view_slot + 0x34u) = d;
}

static int32_t q66_tv_insert_widget_page(void *tv)
{
    typedef void *(*heap_malloc_fn)(size_t);
    typedef void (*heap_free_fn)(void *);
    struct q66_tv_page_desc **old_pages;
    struct q66_tv_page_desc **new_pages;
    struct q66_tv_page_desc *our_desc;
    int32_t page_count;
    int32_t view_cnt;
    int32_t mid;
    int32_t right_slots;
    int32_t n_slots = 0;
    int32_t k;
    void *slots[Q66_TV_MAX_RIGHT_SLOTS];

    if (tv == 0) return 0;
    old_pages = *(struct q66_tv_page_desc **volatile *)((uintptr_t)tv + 0x68u);
    page_count = *(volatile int32_t *)((uintptr_t)tv + 0x70u);
    view_cnt = *(volatile int32_t *)((uintptr_t)tv + 0x78u);
    if (old_pages == 0 || page_count < 2 || view_cnt < 3 || view_cnt > page_count) {
        return 0;
    }

    mid = view_cnt / 2;
    right_slots = view_cnt - mid - 1;
    if (right_slots <= 0) return 0;
    if (right_slots > Q66_TV_MAX_RIGHT_SLOTS) {
        right_slots = Q66_TV_MAX_RIGHT_SLOTS;
    }
    if (right_slots >= page_count) {
        right_slots = page_count - 1;
    }

    for (k = 1; k <= right_slots; k++) {
        if (old_pages[k] == 0 || old_pages[k]->page_obj == 0) break;
        slots[k - 1] = old_pages[k]->page_obj;
        n_slots++;
    }
    if (n_slots < 1) return 0;

    our_desc = (struct q66_tv_page_desc *)
        ((heap_malloc_fn)(uintptr_t)CANOPUS_SUP_HEAP_MALLOC)(sizeof(*our_desc));
    if (our_desc == 0) return 0;

    new_pages = (struct q66_tv_page_desc **)
        ((heap_malloc_fn)(uintptr_t)CANOPUS_SUP_HEAP_MALLOC)(
            (size_t)(page_count + 1) * sizeof(*new_pages));
    if (new_pages == 0) {
        ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(our_desc);
        return 0;
    }

    canopus_memset(our_desc, 0, sizeof(*our_desc));
    our_desc->on_create = q66_widget_page_on_create;
    our_desc->on_destroy = q66_widget_page_on_destroy;
    our_desc->on_active = q66_widget_page_on_active;

    new_pages[0] = old_pages[0];
    new_pages[1] = our_desc;
    for (k = 1; k < page_count; k++) {
        new_pages[k + 1] = old_pages[k];
    }

    for (k = 1; k <= n_slots; k++) {
        q66_tv_detach_page(old_pages[k]);
    }

    *(struct q66_tv_page_desc **volatile *)((uintptr_t)tv + 0x68u) = new_pages;
    *(volatile int32_t *)((uintptr_t)tv + 0x70u) = page_count + 1;
    ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(old_pages);

    for (k = 1; k <= n_slots; k++) {
        q66_tv_attach_page(new_pages[k], slots[k - 1]);
    }

    s_q66_w.mounted_tv = tv;
    s_q66_w.page_handle = our_desc;
    return 1;
}

static void q66_widget_tick(void)
{
    void *tv;
    uint32_t count;
    uint8_t should_hide;

    if (!s_q66_w.active) return;

    tv = *(void *volatile *)(uintptr_t)Q66_HOME_TV_ADDR;
    if (tv == 0) {
        if (s_q66_w.mounted_tv != 0 || s_q66_w.page_handle != 0) {
            q66_widget_clear_refs();
            s_q66_w.mounted_tv = 0;
            s_q66_w.page_handle = 0;
            s_q66_w.page_obj = 0;
            s_q66_w.struct_dirty = 1u;
        }
        return;
    }

    if (tv != s_q66_w.mounted_tv) {
        q66_widget_clear_refs();
        s_q66_w.mounted_tv = 0;
        s_q66_w.page_handle = 0;
        s_q66_w.page_obj = 0;
        s_q66_w.struct_dirty = 1u;
    }

    count = q66_count_widgets();
    if (s_q66_w.page_handle == 0 && count > 0u && luminkit_core_widget_enabled()) {
        uint8_t tv_flags = *(volatile uint8_t *)((uintptr_t)tv + 0x8du);
        int32_t active_idx = *(volatile int32_t *)((uintptr_t)tv + 0x64u);
        if ((tv_flags & 1u) != 0u && active_idx == 0) {
            (void)q66_tv_insert_widget_page(tv);
        }
    }

    if (s_q66_w.page_obj != 0) {
        if (s_q66_w.struct_dirty) {
            q66_unmount_deck_if_alive(s_q66_w.page_obj);
            if (count > 0u && luminkit_core_widget_enabled()) {
                q66_mount_deck(s_q66_w.page_obj);
            } else {
                s_q66_w.struct_dirty = 0u;
                s_q66_w.visual_dirty = 0u;
            }
        } else if (s_q66_w.lk_deck == 0 && count > 0u && luminkit_core_widget_enabled()) {
            q66_mount_deck(s_q66_w.page_obj);
        } else if (s_q66_w.visual_dirty) {
            q66_widget_sync_visuals_now();
        }

        if (s_q66_w.lk_deck != 0) {
            should_hide = luminkit_core_widget_enabled() ? 0u : 1u;
            if (should_hide != s_q66_w.last_hidden) {
                if (should_hide) {
                    q66_add_flag(s_q66_w.lk_deck, Q66_LV_FLAG_HIDDEN);
                } else {
                    q66_clear_flag(s_q66_w.lk_deck, Q66_LV_FLAG_HIDDEN);
                }
                ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(s_q66_w.page_obj);
                s_q66_w.last_hidden = should_hide;
            }
        }
    }
}

static void q66_widget_on_activate(void)
{
    canopus_memset(&s_q66_w, 0, sizeof(s_q66_w));
    s_q66_w.active = 1u;
}

static void q66_widget_on_deactivate(void)
{
    s_q66_w.active = 0u;
    if (s_q66_w.page_obj != 0) {
        q66_unmount_deck_if_alive(s_q66_w.page_obj);
    }
    if (s_q66_w.page_handle != 0) {
        struct q66_tv_page_desc *pdesc = (struct q66_tv_page_desc *)s_q66_w.page_handle;
        pdesc->on_create = 0;
        pdesc->on_destroy = 0;
        pdesc->on_active = 0;
        pdesc->on_unused = 0;
        pdesc->on_free = 0;
    }
    canopus_memset(&s_q66_w, 0, sizeof(s_q66_w));
}

static int32_t q66_widget_attach(const struct canopus_context_v1 *ctx,
                                 int32_t widget_id,
                                 const struct luminkit_widget_desc_v1 *desc)
{
    uint32_t i;
    int32_t free_idx = -1;
    struct q66_widget_entry *e;
    (void)ctx;

    if (widget_id <= 0 || desc == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_q66_w.widgets[i].used && s_q66_w.widgets[i].widget_id == widget_id) {
            return LUMINKIT_ERR_EXIST;
        }
        if (!s_q66_w.widgets[i].used && free_idx < 0) free_idx = (int32_t)i;
    }
    if (free_idx < 0) return LUMINKIT_ERR_NOMEM;

    e = &s_q66_w.widgets[free_idx];
    canopus_memset(e, 0, sizeof(*e));
    e->used = 1u;
    e->widget_id = widget_id;
    e->size_class = desc->size_class;
    e->layout_kind = desc->layout_kind;
    e->flags = desc->flags;
    e->has_action = (desc->on_action != 0) ? 1u : 0u;
    (void)luminkit_str_copy(e->title, sizeof(e->title), desc->title);
    (void)luminkit_str_copy(e->subtitle, sizeof(e->subtitle), desc->subtitle);
    (void)luminkit_str_copy(e->icon_path, sizeof(e->icon_path), desc->icon_path);
    q66_widget_copy_payload(e->payload_text, sizeof(e->payload_text),
                            desc->payload, desc->payload_len);
    e->has_icon = (e->icon_path[0] != '\0') ? 1u : 0u;
    s_q66_w.struct_dirty = 1u;
    return LUMINKIT_OK;
}

static int32_t q66_widget_refresh(const struct canopus_context_v1 *ctx,
                                  int32_t widget_id,
                                  const struct luminkit_widget_update_v1 *upd)
{
    uint32_t i;
    (void)ctx;

    if (widget_id <= 0 || upd == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        struct q66_widget_entry *e = &s_q66_w.widgets[i];
        if (e->used && e->widget_id == widget_id) {
            uint8_t old_has_icon = e->has_icon;
            uint8_t new_has_icon;

            if (upd->title != 0) {
                (void)luminkit_str_copy(e->title, sizeof(e->title), upd->title);
            }
            if (upd->subtitle != 0) {
                (void)luminkit_str_copy(e->subtitle, sizeof(e->subtitle), upd->subtitle);
            }
            if (upd->icon_path != 0) {
                (void)luminkit_str_copy(e->icon_path, sizeof(e->icon_path), upd->icon_path);
            }
            if (upd->payload != 0) {
                q66_widget_copy_payload(e->payload_text, sizeof(e->payload_text),
                                        upd->payload, upd->payload_len);
            }
            new_has_icon = (e->icon_path[0] != '\0') ? 1u : 0u;
            if (new_has_icon != old_has_icon) {
                s_q66_w.struct_dirty = 1u;
            } else {
                s_q66_w.visual_dirty = 1u;
            }
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t q66_widget_detach(const struct canopus_context_v1 *ctx,
                                 int32_t widget_id)
{
    uint32_t i;
    (void)ctx;

    if (widget_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_q66_w.widgets[i].used && s_q66_w.widgets[i].widget_id == widget_id) {
            canopus_memset(&s_q66_w.widgets[i], 0, sizeof(s_q66_w.widgets[i]));
            s_q66_w.struct_dirty = 1u;
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}
