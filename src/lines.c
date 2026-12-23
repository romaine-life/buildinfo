// What an app's Info says (buildinfo.h): read from the stamp and the release's record.
#include "buildinfo_internal.h"
#include "buildinfo_record.h"
#include "platform/core.h"
#include "platform/file.h"

#include <stdckdint.h>

const str buildinfo_no_checkout = STR("no checkout on this PC");
const str buildinfo_repos_root = STR("D:\\repos");

static void lines_unreadable(str why, struct buf *out) {
    buf_put(out, STR("could not be read: "));
    buf_put(out, why);
}

// n of unit ago, in words.
static void lines_ago(int64_t n, const char *unit, struct buf *out) {
    if (n == 1) {
        buf_format(out, "1 %s ago", unit);
    } else {
        buf_format(out, "%lld %ss ago", (long long)n, unit);
    }
}

// How long ago, from nanoseconds, as Go's Duration held them (saturated at int64's ends).
static void lines_elapsed(int64_t nanos, struct buf *out) {
    const int64_t minute = INT64_C(60) * 1000000000, hour = 60 * minute, day = 24 * hour;
    if (nanos < minute) {
        buf_put(out, STR("just now"));
    } else if (nanos < hour) {
        lines_ago(nanos / minute, "minute", out);
    } else if (nanos < day) {
        lines_ago(nanos / hour, "hour", out);
    } else {
        lines_ago(nanos / day, "day", out);
    }
}

void buildinfo_built_at(str stamped, struct timespec now, struct buf *out) {
    if (stamped.len == 0) {
        buf_put(out, buildinfo_unstamped);
        return;
    }
    struct date_moment at;
    struct error err;
    if (buildinfo_parse_built(stamped, &at, &err) != status_ok) {
        lines_unreadable(error_text(&err), out);
        return;
    }
    // Go's "Jan 2, 3:04 PM", with ", 2006" after the day when the year isn't this one.
    at.offset = date_us_pacific_offset(at.unix);
    struct date_moment today = {.unix = (int64_t)now.tv_sec};
    today.offset = date_us_pacific_offset(today.unix);
    bool this_year = date_wall_of(at).year == date_wall_of(today).year;
    date_format(out, at, this_year ? "Jan 2, 3:04 PM" : "Jan 2, 2006, 3:04 PM");
    buf_put(out, STR(" Pacific ("));
    // Go's Sub keeps nanoseconds, so a build 59.5 seconds ago is under a minute, and holds them in
    // an int64, so a gap past about 292 years reads as that much.
    int64_t seconds = 0, nanos = 0;
    bool over = ckd_sub(&seconds, (int64_t)now.tv_sec, at.unix) || ckd_mul(&nanos, seconds, 1000000000) ||
                ckd_add(&nanos, nanos, (int64_t)now.tv_nsec - at.nanos);
    if (over) {
        nanos = (int64_t)now.tv_sec < at.unix ? INT64_MIN : INT64_MAX;
    }
    lines_elapsed(nanos, out);
    buf_put_byte(out, ')');
}

// Go's path.Base: the last element of a slash-separated path.
static str lines_base(str path) {
    while (path.len > 0 && path.ptr[path.len - 1] == '/') {
        path.len--;
    }
    if (path.len == 0) {
        return STR("/");
    }
    size_t from = path.len;
    while (from > 0 && path.ptr[from - 1] != '/') {
        from--;
    }
    return str_slice(path, from, path.len - from);
}

// dir and name with the OS's separator between them, as Go's filepath.Join puts it.
static void lines_join(str dir, str name, struct buf *out) {
    buf_put(out, dir);
    char sep = platform_path_separator();
    if (dir.len > 0 && dir.ptr[dir.len - 1] != sep && dir.ptr[dir.len - 1] != '/') {
        buf_put_byte(out, sep);
    }
    buf_put(out, name);
}

void buildinfo_checkout(str repo, str repos, struct buf *out) {
    if (repo.len == 0) {
        buf_put(out, STR("unknown: this build does not know its repo"));
        return;
    }
    struct buf dir, git, reason;
    buf_init(&dir, alloc_heap());
    buf_init(&git, alloc_heap());
    buf_init(&reason, alloc_heap());
    lines_join(repos, lines_base(repo), &dir);
    lines_join(buf_str(&dir), STR(".git"), &git);
    // What is there as Go's os.Stat tells it (platform's): a file or a folder, nothing, or the OS's reason.
    switch (platform_path_stat(buf_str(&git), &reason)) {
    case platform_there_file:
    case platform_there_folder: buf_put(out, buf_str(&dir)); break;
    case platform_there_nothing: buf_put(out, buildinfo_no_checkout); break;
    case platform_there_unknown: lines_unreadable(buf_str(&reason), out); break;
    }
    buf_drop(&reason);
    buf_drop(&git);
    buf_drop(&dir);
}

// A line with this label, whose value is the buf it gives, good until the next one.
static struct buf *lines_add(struct buildinfo_lines *out, str label) {
    if (out->len == out->cap) {
        size_t cap = out->cap == 0 ? 16 : out->cap * 2;
        out->line = out->cap == 0 ? ALLOC(out->a, struct buildinfo_line, cap) : ALLOC_RESIZE(out->a, out->line, out->cap, cap);
        out->values = out->cap == 0 ? ALLOC(out->a, struct buf, cap) : ALLOC_RESIZE(out->a, out->values, out->cap, cap);
        out->cap = cap;
    }
    out->line[out->len] = (struct buildinfo_line){.label = label};
    buf_init(&out->values[out->len], out->a);
    return &out->values[out->len++];
}

static str lines_word(str *text, str end) {
    str word = str_slice(*text, 0, str_find(*text, end));
    *text = str_slice(*text, word.len < text->len ? word.len + 1 : word.len, text->len);
    return word;
}

// A repository by its own name, as people say it.
static str lines_short(str repo) {
    size_t slash = str_find(repo, STR("/"));
    return slash < repo.len ? str_slice(repo, slash + 1, repo.len) : repo;
}

// What came with this number, a line each: what was said of it, and whose change it was.
static void lines_changed(const struct buildinfo_number *n, struct buildinfo_lines *out) {
    struct buf *first = lines_add(out, STR("Changed"));
    if (str_eq(n->before, STR("-"))) {
        buf_put(first, STR("nothing: this is its first version"));
        return;
    }
    buf_format(first, "since %.*s:", (int)n->before.len, n->before.ptr);
    size_t said = 0;
    for (str rest = n->lines; rest.len > 0;) {
        str line = lines_word(&rest, STR("\n")), word = lines_word(&line, STR(" "));
        if (str_eq(word, STR("change"))) {
            str whose = lines_short(lines_word(&line, STR(" ")));
            (void)lines_word(&line, STR(" "));
            buf_format(lines_add(out, STR("")), "  %.*s (%.*s)", (int)line.len, line.ptr, (int)whose.len, whose.ptr);
            said++;
        } else if (str_eq(word, STR("quiet"))) {
            str count = lines_word(&line, STR(" "));
            struct buf *b = lines_add(out, STR(""));
            buf_format(b, "  %.*s%s with nothing you'd notice (", (int)count.len, count.ptr, said > 0 ? " more" : "");
            for (const char *between = ""; line.len > 0; between = ", ") {
                str whose = lines_short(lines_word(&line, STR(" ")));
                buf_format(b, "%s%.*s", between, (int)whose.len, whose.ptr);
            }
            buf_put_byte(b, ')');
            said++;
        } else if (str_eq(word, STR("more"))) {
            buf_format(lines_add(out, STR("")), "  and %.*s more", (int)line.len, line.ptr);
            said++;
        }
    }
    if (said == 0) {
        // The compiler or a library from outside, or the history couldn't be read.
        buf_put(lines_add(out, STR("")), STR("  nothing was said of it"));
    }
}

// Whether text has word among those with a space on either side.
static bool lines_has(const struct buf *text, str word) {
    struct buf spaced;
    buf_init(&spaced, alloc_heap());
    buf_format(&spaced, " %.*s ", (int)word.len, word.ptr);
    bool has = str_find(buf_str(text), buf_str(&spaced)) < text->len;
    buf_drop(&spaced);
    return has;
}

// Each of words, up to a space, that isn't there yet.
static void lines_gather(struct buf *there, str words) {
    while (words.len > 0) {
        str word = lines_short(lines_word(&words, STR(" ")));
        if (!lines_has(there, word)) {
            buf_put(there, word);
            buf_put_byte(there, ' ');
        }
    }
}

// The words of there, a comma between, after start; nothing for none.
static void lines_listed(const struct buf *there, const char *start, struct buf *out) {
    const char *before = start;
    for (str rest = str_slice(buf_str(there), 1, there->len - 1); rest.len > 0; before = ", ") {
        str word = lines_word(&rest, STR(" "));
        buf_format(out, "%s%.*s", before, (int)word.len, word.ptr);
    }
    if (there->len > 1) {
        buf_put_byte(out, '\n');
    }
}

void buildinfo_release_changed(str record, str version, struct buf *out) {
    // A change is known by its part and its commit, as the parts of many apps are the same ones.
    struct buf said, quiet;
    buf_init(&said, alloc_heap());
    buf_init(&quiet, alloc_heap());
    buf_put_byte(&said, ' ');
    buf_put_byte(&quiet, ' ');
    const size_t from = out->len;
    struct buildinfo_number n;
    for (str rest = record; buildinfo_record_take(&rest, &n);) {
        if (!str_eq(n.ix, version)) {
            continue;
        }
        for (str lines = n.lines; lines.len > 0;) {
            str line = lines_word(&lines, STR("\n")), word = lines_word(&line, STR(" "));
            if (str_eq(word, STR("quiet"))) {
                (void)lines_word(&line, STR(" "));
                lines_gather(&quiet, line);
            } else if (str_eq(word, STR("change"))) {
                str whose = lines_word(&line, STR(" ")), commit = lines_word(&line, STR(" "));
                struct buf which;
                buf_init(&which, alloc_heap());
                buf_format(&which, "%.*s@%.*s", (int)whose.len, whose.ptr, (int)commit.len, commit.ptr);
                if (!lines_has(&said, buf_str(&which))) {
                    buf_format(&said, "%.*s ", (int)which.len, which.ptr);
                    whose = lines_short(whose);
                    buf_format(out, "%.*s (%.*s)\n", (int)line.len, line.ptr, (int)whose.len, whose.ptr);
                }
                buf_drop(&which);
            }
        }
    }
    lines_listed(&quiet, "Nothing you'd notice: ", out);
    if (out->len == from) {
        buf_put(out, STR("nothing was said of it\n"));
    }
    for (str rest = record; buildinfo_record_take(&rest, &n);) {
        if (str_eq(n.ix, version)) {
            str name = lines_short(n.repo);
            buf_format(out, "%.*s %.*s\n", (int)name.len, name.ptr, (int)n.version.len, n.version.ptr);
        }
    }
    buf_drop(&quiet);
    buf_drop(&said);
}

static uint64_t lines_number(str digits) {
    uint64_t n = 0;
    for (size_t i = 0; i < digits.len && digits.ptr[i] >= '0' && digits.ptr[i] <= '9' && n < UINT64_MAX / 100; i++) {
        n = n * 10 + (uint64_t)(digits.ptr[i] - '0');
    }
    return n;
}

static uint64_t lines_kb(uint64_t bytes) {
    return (bytes + 512) / 1024;
}

// Its size: its own code, the two largest of the parts it shares, and the rest together.
static void lines_made_of(const struct buildinfo_number *n, struct buildinfo_lines *out) {
    enum : size_t { named = 3 };
    str names[named] = {};
    uint64_t bytes[named] = {}, all = 0;
    for (str rest = n->lines; rest.len > 0;) {
        str line = lines_word(&rest, STR("\n"));
        if (!str_eq(lines_word(&line, STR(" ")), STR("part"))) {
            continue;
        }
        str name = lines_word(&line, STR(" "));
        uint64_t size = lines_number(lines_word(&line, STR(" ")));
        all += size;
        size_t at = str_eq(name, n->repo) ? 0 : size > bytes[1] ? 1 : size > bytes[2] ? 2 : named;
        if (at == 1) {
            names[2] = names[1];
            bytes[2] = bytes[1];
        }
        if (at < named) {
            names[at] = name;
            bytes[at] = size;
        }
    }
    if (all == 0) {
        return;
    }
    struct buf *b = lines_add(out, STR("Made of"));
    buf_format(b, "%llu KB:", (unsigned long long)lines_kb(all));
    uint64_t left = all;
    for (size_t i = 0; i < named; i++) {
        if (names[i].len > 0) {
            str name = lines_short(names[i]);
            buf_format(b, "%s %.*s %llu", i > 0 ? "," : "", (int)name.len, name.ptr, (unsigned long long)lines_kb(bytes[i]));
            left -= bytes[i];
        }
    }
    if (left > 0) {
        buf_format(b, ", other shared code %llu", (unsigned long long)lines_kb(left));
    }
}

static void lines_needs(const struct buildinfo_number *n, struct buildinfo_lines *out) {
    struct buf *b = lines_add(out, STR("Needs"));
    for (str rest = n->lines; rest.len > 0;) {
        str line = lines_word(&rest, STR("\n"));
        if (str_eq(lines_word(&line, STR(" ")), STR("needs"))) {
            buf_put(b, b->len > 0 ? STR(", ") : STR(""));
            buf_put(b, line);
        }
    }
    if (b->len == 0) {
        buf_put(b, STR("nothing outside ix"));
    }
}

// Its doors, from the stamp's (ix/decl's decl_doors_write): each of the part's a line, its way, name and where, and
// what proves who calls or is called.
static void lines_doors(str doors, str repo, struct buildinfo_lines *out) {
    size_t first = out->len;
    for (str rest = doors; rest.len > 0;) {
        str line = lines_word(&rest, STR("\n"));
        if (line.len == 0 || line.ptr[0] == ' ') {
            continue;
        }
        str way = lines_word(&line, STR(" "));
        if (str_eq(lines_word(&line, STR(" ")), repo)) {
            buf_format(lines_add(out, out->len == first ? STR("Doors") : STR("")), "%.*s %.*s", (int)way.len, way.ptr,
                       (int)line.len, line.ptr);
        }
    }
    if (out->len == first) {
        buf_put(lines_add(out, STR("Doors")), doors.len > 0 ? STR("none declared") : STR("none declared by any part"));
    }
}

void buildinfo_stamp_lines(struct buildinfo_stamp stamp, str repo, struct buildinfo_exe exe, str repos,
                           struct timespec now, struct allocator *a, struct buildinfo_lines *out) {
    *out = (struct buildinfo_lines){.a = a};
    struct buildinfo_number n = {};
    bool counted = buildinfo_record_find(stamp.record, repo, &n);
    struct buf *b = lines_add(out, STR("Version"));
    if (counted) {
        buf_format(b, "%.*s, in ix %.*s", (int)n.version.len, n.version.ptr, (int)stamp.version.len, stamp.version.ptr);
        if (!str_eq(n.ix, stamp.version) && !str_eq(n.ix, STR("-"))) {
            buf_format(b, " since %.*s", (int)n.ix.len, n.ix.ptr);
        }
    } else if (stamp.version.len > 0) {
        buf_format(b, "no number of its own, in ix %.*s", (int)stamp.version.len, stamp.version.ptr);
    } else {
        buf_put(b, buildinfo_unstamped);
    }
    bool came = counted && !str_eq(n.ix, STR("-")); // with a release that counted it
    buildinfo_built_at(came ? n.built : stamp.built, now, lines_add(out, STR("Built")));
    if (came) {
        lines_changed(&n, out);
        lines_made_of(&n, out);
        lines_needs(&n, out);
    }
    lines_doors(stamp.doors, repo, out);
    buf_put(lines_add(out, STR("Repo")), repo);
    b = lines_add(out, STR("Link"));
    if (stamp.server.len > 0) {
        str server = stamp.server;
        while (server.len > 0 && server.ptr[server.len - 1] == '/') {
            server.len--;
        }
        buf_format(b, "%.*s/%.*s", (int)server.len, server.ptr, (int)repo.len, repo.ptr);
    } else {
        buf_put(b, buildinfo_unstamped);
    }
    b = lines_add(out, STR("Installed"));
    if (exe.ok) {
        buf_put(b, exe.text);
    } else {
        lines_unreadable(exe.text, b);
    }
    buildinfo_checkout(repo, repos, lines_add(out, STR("Checkout")));
    for (size_t i = 0; i < out->len; i++) {
        out->line[i].value = buf_str(&out->values[i]);
    }
}

void buildinfo_read(str repo, struct timespec now, struct allocator *a, struct buildinfo_lines *out) {
    struct buf exe;
    buf_init(&exe, alloc_heap());
    bool ok = platform_image_file(&exe);
    buildinfo_stamp_lines(buildinfo_current(), repo, (struct buildinfo_exe){.ok = ok, .text = buf_str(&exe)},
                          buildinfo_repos_root, now, a, out);
    buf_drop(&exe);
}

void buildinfo_lines_drop(struct buildinfo_lines *lines) {
    for (size_t i = 0; i < lines->len; i++) {
        buf_drop(&lines->values[i]);
    }
    if (lines->cap > 0) {
        ALLOC_DROP(lines->a, lines->line, lines->cap);
        ALLOC_DROP(lines->a, lines->values, lines->cap);
    }
    *lines = (struct buildinfo_lines){};
}
