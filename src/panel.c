// The info panel laid out as plain rows, by grapheme cluster and width (ix/uniseg).
#include "buildinfo_internal.h"

#include "uniseg.h"

static struct buf *panel_push(struct buildinfo_rows *rows) {
    if (rows->len == rows->cap) {
        size_t cap = rows->cap == 0 ? 16 : rows->cap * 2;
        rows->row = rows->cap == 0 ? ALLOC(rows->a, struct buf, cap) : ALLOC_RESIZE(rows->a, rows->row, rows->cap, cap);
        rows->cap = cap;
    }
    struct buf *b = &rows->row[rows->len++];
    buf_init(b, rows->a);
    return b;
}

static void panel_truncate(struct buildinfo_rows *rows, size_t len) {
    while (rows->len > len) {
        buf_drop(&rows->row[--rows->len]);
    }
}

// The rows of s no wider than width, broken between grapheme clusters, a cluster wider than a row
// written as ?. Each row is pushed onto rows; s gives at least one, empty if s is.
static void panel_split(str s, size_t width, struct buildinfo_rows *rows) {
    struct buf *row = panel_push(rows);
    size_t used = 0;
    int32_t state = -1;
    while (s.len > 0) {
        struct uniseg_cluster c = uniseg_first_grapheme_cluster(s, state);
        s = c.rest;
        state = c.state;
        if (used > 0 && used + c.width > width) {
            row = panel_push(rows);
            used = 0;
        }
        if (c.width > width) {
            buf_put_byte(row, '?');
            used++;
            continue;
        }
        buf_put(row, c.cluster);
        used += c.width;
    }
}

// The first row of s split to width, alone.
static void panel_first(str s, size_t width, struct buildinfo_rows *rows) {
    size_t at = rows->len;
    panel_split(s, width, rows);
    panel_truncate(rows, at + 1);
}

// s with every control character (Unicode's Cc: C0, DEL and C1) a space, so an error's text can't
// move the cursor or break a row.
static void panel_clean(str s, struct buf *out) {
    for (size_t i = 0; i < s.len; i++) {
        unsigned char c = (unsigned char)s.ptr[i];
        if (c < 0x20 || c == 0x7f) {
            buf_put_byte(out, ' ');
        } else if (c == 0xc2 && i + 1 < s.len && (unsigned char)s.ptr[i + 1] >= 0x80 &&
                   (unsigned char)s.ptr[i + 1] <= 0x9f) {
            buf_put_byte(out, ' ');
            i++;
        } else {
            buf_put_byte(out, (char)c);
        }
    }
}

static void panel_spaces(struct buf *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        buf_put_byte(b, ' ');
    }
}

void buildinfo_panel(const struct buildinfo_line *lines, size_t count, size_t width, size_t height,
                     struct allocator *a, struct buildinfo_rows *out) {
    *out = (struct buildinfo_rows){.a = a};
    width = width < 1 ? 1 : width;
    height = height < 1 ? 1 : height;
    size_t column = 0;
    for (size_t i = 0; i < count; i++) {
        size_t w = uniseg_string_width(lines[i].label) + 2;
        column = w > column ? w : column;
    }
    panel_first(STR("Info"), width, out);
    panel_push(out);
    struct buf value, text;
    buf_init(&value, alloc_heap());
    buf_init(&text, alloc_heap());
    for (size_t i = 0; i < count; i++) {
        buf_clear(&value);
        panel_clean(lines[i].value, &value);
        if (width < column + 16) {
            buf_clear(&text);
            if (lines[i].label.len > 0) { // none: it goes on from the one above
                buf_put(&text, lines[i].label);
                buf_put(&text, STR(": "));
            }
            buf_put(&text, buf_str(&value));
            panel_split(buf_str(&text), width, out);
            continue;
        }
        size_t at = out->len;
        panel_split(buf_str(&value), width - column, out);
        // Each part after its label, or the label's width of spaces after the first.
        for (size_t r = at; r < out->len; r++) {
            buf_clear(&text);
            if (r == at) {
                buf_put(&text, lines[i].label);
                panel_spaces(&text, column - uniseg_string_width(lines[i].label));
            } else {
                panel_spaces(&text, column);
            }
            buf_put(&text, buf_str(&out->row[r]));
            buf_clear(&out->row[r]);
            buf_put(&out->row[r], buf_str(&text));
        }
    }
    buf_drop(&text);
    buf_drop(&value);
    panel_push(out);
    str closing = STR("Any key closes this");
    if (out->len + 1 > height) {
        panel_truncate(out, height - 1);
        closing = STR("Enlarge to read it all. Any key closes this");
    }
    panel_first(closing, width, out);
}

void buildinfo_rows_drop(struct buildinfo_rows *rows) {
    panel_truncate(rows, 0);
    if (rows->cap > 0) {
        ALLOC_DROP(rows->a, rows->row, rows->cap);
    }
    *rows = (struct buildinfo_rows){};
}
