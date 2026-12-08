// The info panel's lines: the repo and its link, the version, when it was built, where it runs from
// and its checkout.
#include "buildinfo_internal.h"

#include <stdckdint.h>

const str buildinfo_no_checkout = STR("no checkout on this PC");
const str buildinfo_repos_root = STR("D:\\repos");

static str lines_or(str value) {
    return value.len == 0 ? buildinfo_unstamped : value;
}

static void lines_unreadable(str why, struct buf *out) {
    buf_put(out, STR("could not be read: "));
    buf_put(out, why);
}

static const char *const lines_months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                           "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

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
    struct buildinfo_instant at;
    struct error err;
    if (buildinfo_parse_built(stamped, &at, &err) != status_ok) {
        lines_unreadable(error_text(&err), out);
        return;
    }
    // Go's "Jan 2, 3:04 PM", with ", 2006" after the day when the year isn't this one; Go writes
    // a year before 1 as -0001, at least four digits after its sign.
    struct buildinfo_wall local = buildinfo_pacific(at.seconds);
    struct buildinfo_wall today = buildinfo_pacific((int64_t)now.tv_sec);
    buf_format(out, "%s %d", lines_months[local.month - 1], local.day);
    if (local.year != today.year) {
        long long year = local.year < 0 ? -(long long)local.year : (long long)local.year;
        buf_format(out, ", %s%04lld", local.year < 0 ? "-" : "", year);
    }
    int hour12 = local.hour % 12 == 0 ? 12 : local.hour % 12;
    buf_format(out, ", %d:%02d %s Pacific (", hour12, local.minute, local.hour < 12 ? "AM" : "PM");
    // Go's Sub keeps nanoseconds, so a build 59.5 seconds ago is under a minute, and holds them in
    // an int64, so a gap past about 292 years reads as that much.
    int64_t seconds = 0, nanos = 0;
    bool over = ckd_sub(&seconds, (int64_t)now.tv_sec, at.seconds) || ckd_mul(&nanos, seconds, 1000000000) ||
                ckd_add(&nanos, nanos, (int64_t)now.tv_nsec - at.nanos);
    if (over) {
        nanos = (int64_t)now.tv_sec < at.seconds ? INT64_MIN : INT64_MAX;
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
    char sep = buildinfo_os_separator();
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
    enum buildinfo_os_found found = buildinfo_os_stat(buf_str(&git), &reason);
    switch (found) {
    case BUILDINFO_OS_FOUND: buf_put(out, buf_str(&dir)); break;
    case BUILDINFO_OS_MISSING: buf_put(out, buildinfo_no_checkout); break;
    case BUILDINFO_OS_FAILED: lines_unreadable(buf_str(&reason), out); break;
    }
    buf_drop(&reason);
    buf_drop(&git);
    buf_drop(&dir);
}

void buildinfo_stamp_lines(struct buildinfo_stamp stamp, struct buildinfo_exe exe, str repos, struct timespec now,
                           struct allocator *a, struct buildinfo_lines *out) {
    static const str labels[BUILDINFO_LINES] = {STR("Repo"),  STR("Link"),      STR("Version"),
                                                STR("Built"), STR("Installed"), STR("Checkout")};
    for (size_t i = 0; i < BUILDINFO_LINES; i++) {
        buf_init(&out->values[i], a);
    }
    buf_put(&out->values[0], lines_or(stamp.repo));
    if (stamp.server.len > 0 && stamp.repo.len > 0) {
        str server = stamp.server;
        while (server.len > 0 && server.ptr[server.len - 1] == '/') {
            server.len--;
        }
        buf_put(&out->values[1], server);
        buf_put_byte(&out->values[1], '/');
        buf_put(&out->values[1], stamp.repo);
    } else {
        buf_put(&out->values[1], buildinfo_unstamped);
    }
    buf_put(&out->values[2], lines_or(stamp.version));
    buildinfo_built_at(stamp.built, now, &out->values[3]);
    if (exe.ok) {
        buf_put(&out->values[4], exe.text);
    } else {
        lines_unreadable(exe.text, &out->values[4]);
    }
    buildinfo_checkout(stamp.repo, repos, &out->values[5]);
    for (size_t i = 0; i < BUILDINFO_LINES; i++) {
        out->line[i] = (struct buildinfo_line){.label = labels[i], .value = buf_str(&out->values[i])};
    }
}

void buildinfo_read(struct timespec now, struct allocator *a, struct buildinfo_lines *out) {
    struct buf exe;
    buf_init(&exe, alloc_heap());
    bool ok = buildinfo_os_executable(&exe);
    buildinfo_stamp_lines(buildinfo_current(), (struct buildinfo_exe){.ok = ok, .text = buf_str(&exe)},
                          buildinfo_repos_root, now, a, out);
    buf_drop(&exe);
}

void buildinfo_lines_drop(struct buildinfo_lines *lines) {
    for (size_t i = 0; i < BUILDINFO_LINES; i++) {
        buf_drop(&lines->values[i]);
        lines->line[i] = (struct buildinfo_line){};
    }
}
