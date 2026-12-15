// The Rust's unit tests (src/tests.rs, the Go package's carried over one for one), and the stamp's
// two time formats.
#include "../src/buildinfo_internal.h"

#include <test_harness.h>

#include "uniseg.h"

static const struct buildinfo_stamp fixture = {
    .repo = STR("romaine-life/at-home-tools"),
    .server = STR("https://forgejo.romaine.life"),
    .version = STR("v1.0.90"),
    .built = STR("2026-11-02T23:14:00Z"),
};

// A moment from RFC 3339, for the tests' clocks.
static struct timespec at(const char *rfc3339) {
    struct buildinfo_instant t = {};
    struct error err;
    if (buildinfo_parse_built(str_from(rfc3339), &t, &err) != status_ok) {
        fault("%s: %s", rfc3339, err.text);
    }
    return (struct timespec){.tv_sec = (time_t)t.seconds, .tv_nsec = t.nanos};
}

static struct timespec soon(void) {
    return at("2026-11-04T23:14:00Z");
}

// A folder of the test's own under out/, empty.
static void scratch(const char *name, struct buf *out) {
    buf_init(out, alloc_heap());
    buf_format(out, "out%cbuildinfo-test%c%s", buildinfo_os_separator(), buildinfo_os_separator(), name);
    buildinfo_os_remove_tree(buf_str(out));
    if (!buildinfo_os_make_dirs(buf_str(out))) {
        fault("could not make %.*s", (int)out->len, out->ptr);
    }
}

// dir, the separator and name.
static void join(str dir, const char *name, struct buf *out) {
    buf_init(out, alloc_heap());
    buf_put(out, dir);
    buf_put_byte(out, buildinfo_os_separator());
    buf_put(out, str_from(name));
}

static str value(const struct buildinfo_lines *lines, const char *label) {
    for (size_t i = 0; i < BUILDINFO_LINES; i++) {
        if (str_eq(lines->line[i].label, str_from(label))) {
            return lines->line[i].value;
        }
    }
    fault("no %s line", label);
}

static struct buildinfo_exe ok(const char *exe) {
    return (struct buildinfo_exe){.ok = true, .text = str_from(exe)};
}

TEST(stamped_build_names_its_repo_and_release) {
    struct buf repos, dir, git;
    scratch("stamped", &repos);
    join(buf_str(&repos), "at-home-tools", &dir);
    join(buf_str(&dir), ".git", &git);
    CHECK(buildinfo_os_make_dirs(buf_str(&git)));
    struct buildinfo_lines lines;
    buildinfo_stamp_lines(fixture, ok("C:\\tools\\v1.0.90\\activity.exe"), buf_str(&repos), soon(), alloc_heap(),
                          &lines);
    const struct {
        const char *label;
        str want;
    } want[] = {
        {"Repo", STR("romaine-life/at-home-tools")},
        {"Link", STR("https://forgejo.romaine.life/romaine-life/at-home-tools")},
        {"Version", STR("v1.0.90")},
        {"Built", STR("Nov 2, 3:14 PM Pacific (2 days ago)")},
        {"Installed", STR("C:\\tools\\v1.0.90\\activity.exe")},
        {"Checkout", buf_str(&dir)},
    };
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++) {
        EXPECT_CSTR_EQ(lines.line[i].label.ptr, want[i].label);
        EXPECT_STR_EQ(value(&lines, want[i].label), want[i].want);
    }
    buildinfo_lines_drop(&lines);
    buildinfo_os_remove_tree(buf_str(&repos));
    buf_drop(&git);
    buf_drop(&dir);
    buf_drop(&repos);
}

TEST(unstamped_build_says_so_rather_than_showing_blanks) {
    struct buf repos;
    scratch("unstamped", &repos);
    struct buildinfo_lines lines;
    buildinfo_stamp_lines((struct buildinfo_stamp){}, ok("C:\\dev\\activity.exe"), buf_str(&repos), soon(),
                          alloc_heap(), &lines);
    for (size_t i = 0; i < 4; i++) {
        const char *label = (const char *[]){"Repo", "Link", "Version", "Built"}[i];
        EXPECT_STR_EQ(value(&lines, label), STR("development build, not from CI"));
    }
    str checkout = value(&lines, "Checkout");
    EXPECT(!str_eq(checkout, buildinfo_no_checkout) && checkout.len > 0);
    for (size_t i = 0; i < BUILDINFO_LINES; i++) {
        str v = lines.line[i].value;
        bool blank = true;
        for (size_t j = 0; j < v.len && blank; j++) {
            blank = v.ptr[j] == ' ' || v.ptr[j] == '\t';
        }
        EXPECT(!blank);
    }
    buildinfo_lines_drop(&lines);
    buildinfo_os_remove_tree(buf_str(&repos));
    buf_drop(&repos);
}

TEST(missing_and_unreadable_values_are_stated) {
    struct buf repos;
    scratch("missing", &repos);
    struct buildinfo_lines lines;
    buildinfo_stamp_lines(fixture, (struct buildinfo_exe){.ok = false, .text = STR("no module name")},
                          buf_str(&repos), soon(), alloc_heap(), &lines);
    EXPECT_STR_EQ(value(&lines, "Installed"), STR("could not be read: no module name"));
    EXPECT_STR_EQ(value(&lines, "Checkout"), STR("no checkout on this PC"));
    buildinfo_lines_drop(&lines);

    struct buildinfo_stamp torn = fixture;
    torn.built = STR("yesterday-ish");
    buildinfo_stamp_lines(torn, ok("x"), buf_str(&repos), soon(), alloc_heap(), &lines);
    EXPECT(str_starts_with(value(&lines, "Built"), STR("could not be read: ")));
    buildinfo_lines_drop(&lines);

    struct buildinfo_stamp no_server = fixture;
    no_server.server = STR("");
    buildinfo_stamp_lines(no_server, ok("x"), buf_str(&repos), soon(), alloc_heap(), &lines);
    EXPECT_STR_EQ(value(&lines, "Link"), buildinfo_unstamped);
    buildinfo_lines_drop(&lines);
    buildinfo_os_remove_tree(buf_str(&repos));
    buf_drop(&repos);
}

TEST(checkout_accepts_a_worktree_and_requires_git) {
    struct buf repos, dir, git, got;
    scratch("worktree", &repos);
    join(buf_str(&repos), "at-home-tools", &dir);
    join(buf_str(&dir), ".git", &git);
    CHECK(buildinfo_os_make_dirs(buf_str(&dir)));
    buf_init(&got, alloc_heap());
    buildinfo_checkout(fixture.repo, buf_str(&repos), &got);
    EXPECT_STR_EQ(buf_str(&got), buildinfo_no_checkout); // a folder without .git is not a checkout
    CHECK(buildinfo_os_write(buf_str(&git), STR("gitdir: elsewhere")));
    buf_clear(&got);
    buildinfo_checkout(fixture.repo, buf_str(&repos), &got);
    EXPECT_STR_EQ(buf_str(&got), buf_str(&dir));
    buildinfo_os_remove_tree(buf_str(&repos));
    buf_drop(&got);
    buf_drop(&git);
    buf_drop(&dir);
    buf_drop(&repos);
}

static void built(const char *stamped, const char *now, const char *want) {
    struct buf got;
    buf_init(&got, alloc_heap());
    buildinfo_built_at(str_from(stamped), at(now), &got);
    EXPECT_STR_EQ(buf_str(&got), str_from(want));
    buf_drop(&got);
}

TEST(built_is_pacific_in_plain_elapsed_language) {
    built("2026-07-04T19:00:00Z", "2026-07-04T19:00:20Z", "Jul 4, 12:00 PM Pacific (just now)");
    built("2026-07-04T19:00:00Z", "2026-07-04T19:01:00Z", "Jul 4, 12:00 PM Pacific (1 minute ago)");
    built("2026-07-04T19:00:00Z", "2026-07-04T19:59:59Z", "Jul 4, 12:00 PM Pacific (59 minutes ago)");
    built("2026-12-04T20:00:00Z", "2026-12-04T21:00:00Z", "Dec 4, 12:00 PM Pacific (1 hour ago)");
    built("2026-12-04T20:00:00Z", "2026-12-05T19:00:00Z", "Dec 4, 12:00 PM Pacific (23 hours ago)");
    built("2026-12-04T20:00:00Z", "2026-12-05T20:00:00Z", "Dec 4, 12:00 PM Pacific (1 day ago)");
    built("2025-12-04T20:00:00Z", "2026-01-04T20:00:00Z", "Dec 4, 2025, 12:00 PM Pacific (31 days ago)");
}

// The Rust release suite stamps BUILD_TIME in Unix seconds; the Go builds stamped RFC 3339 with
// milliseconds. Both name the same moment.
TEST(built_reads_unix_seconds_and_go_milliseconds) {
    built("1796414400", "2026-12-05T20:00:00Z", "Dec 4, 12:00 PM Pacific (1 day ago)");
    built("2026-12-04T20:00:00.000Z", "2026-12-05T20:00:00Z", "Dec 4, 12:00 PM Pacific (1 day ago)");
}

// Not in the Rust, whose jiff carried the IANA rules: the rule written here, at its edges (2026's
// changes are 8 March and 1 November), and an offset in the stamp.
TEST(pacific_changes_on_the_us_rule) {
    built("2026-03-08T09:59:00Z", "2026-03-08T10:00:00Z", "Mar 8, 1:59 AM Pacific (1 minute ago)");
    built("2026-03-08T10:00:00Z", "2026-03-08T10:00:00Z", "Mar 8, 3:00 AM Pacific (just now)");
    built("2026-11-01T08:59:00Z", "2026-11-01T09:00:00Z", "Nov 1, 1:59 AM Pacific (1 minute ago)");
    built("2026-11-01T09:00:00Z", "2026-11-01T09:00:00Z", "Nov 1, 1:00 AM Pacific (just now)");
    built("2026-01-01T07:59:59Z", "2026-01-01T08:00:00Z", "Dec 31, 2025, 11:59 PM Pacific (just now)");
    built("2026-07-04T12:00:00-07:00", "2026-07-04T19:00:00Z", "Jul 4, 12:00 PM Pacific (just now)");
}

// Go's words for a stamp it can't read, and the future's elapsed time.
TEST(built_states_what_it_could_not_read) {
    built("yesterday-ish", "2026-07-04T19:00:00Z",
          "could not be read: parsing time \"yesterday-ish\" as \"2006-01-02T15:04:05Z07:00\": cannot parse "
          "\"yesterday-ish\" as \"2006\"");
    built("2026-13-04T19:00:00Z", "2026-07-04T19:00:00Z",
          "could not be read: parsing time \"2026-13-04T19:00:00Z\": month out of range");
    built("2026-07-04T19:00:00Zx", "2026-07-04T19:00:00Z",
          "could not be read: parsing time \"2026-07-04T19:00:00Zx\": extra text: \"x\"");
    built("99999999999999999999", "2026-07-04T19:00:00Z",
          "could not be read: \"99999999999999999999\" is not a time in Unix seconds");
    built("2026-07-05T19:00:00Z", "2026-07-04T19:00:00Z", "Jul 5, 12:00 PM Pacific (just now)");
}

static void lines_of(const char *installed, struct buildinfo_lines *lines) {
    buildinfo_stamp_lines(fixture, ok(installed), STR("out"), soon(), alloc_heap(), lines);
}

TEST(panel_fits_and_keeps_its_closing_line) {
    struct buildinfo_lines lines;
    lines_of("C:\\Program Files\\at-home\\at-home-tools\\v1.0.90\\\xe7\x95\x8c\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92"
             "\xbb.exe",
             &lines);
    const size_t sizes[][2] = {{1, 1}, {2, 3}, {12, 6}, {24, 8}, {40, 20}, {80, 24}, {200, 50}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        size_t width = sizes[s][0], height = sizes[s][1];
        struct buildinfo_rows rows;
        buildinfo_panel(lines.line, BUILDINFO_LINES, width, height, alloc_heap(), &rows);
        EXPECT_LE(rows.len, height);
        for (size_t r = 0; r < rows.len; r++) {
            EXPECT_LE(uniseg_string_width(buf_str(&rows.row[r])), width);
        }
        EXPECT_GT(rows.row[rows.len - 1].len, 0);
        buildinfo_rows_drop(&rows);
    }
    struct buildinfo_rows rows;
    buildinfo_panel(lines.line, BUILDINFO_LINES, 80, 24, alloc_heap(), &rows);
    EXPECT_STR_EQ(buf_str(&rows.row[0]), STR("Info"));
    EXPECT_STR_EQ(buf_str(&rows.row[rows.len - 1]), STR("Any key closes this"));
    buildinfo_rows_drop(&rows);
    buildinfo_panel(lines.line, BUILDINFO_LINES, 80, 4, alloc_heap(), &rows);
    EXPECT(str_starts_with(buf_str(&rows.row[3]), STR("Enlarge"))); // a panel cut short must say so
    buildinfo_rows_drop(&rows);
    buildinfo_lines_drop(&lines);
}

TEST(panel_wraps_long_values_without_losing_them) {
    const str long_value = STR("C:\\Program Files\\at-home\\at-home-tools\\v1.0.90\\activity.exe");
    struct buildinfo_line line = {STR("Installed"), long_value};
    struct buildinfo_rows rows;
    buildinfo_panel(&line, 1, 30, 20, alloc_heap(), &rows);
    struct buf joined;
    buf_init(&joined, alloc_heap());
    size_t indent = STR("Installed  ").len;
    for (size_t r = 2; r + 2 < rows.len; r++) {
        buf_put(&joined, str_slice(buf_str(&rows.row[r]), indent, rows.row[r].len));
    }
    EXPECT_STR_EQ(buf_str(&joined), long_value);
    buf_drop(&joined);
    buildinfo_rows_drop(&rows);
}

// The Rust's case held ESC; the house keeps escape-code literals out of everything but ix/tui's
// escape backend, sessions and the window (kb c-world-strangers-enforced), so it is another C0
// control here: every control character is cleaned alike.
TEST(panel_cannot_carry_terminal_controls) {
    struct buildinfo_line line = {STR("Installed"), STR("bad\x01[31m\r\npath\x07\xc2\x9b")};
    struct buildinfo_rows rows;
    buildinfo_panel(&line, 1, 80, 24, alloc_heap(), &rows);
    for (size_t r = 0; r < rows.len; r++) {
        str row = buf_str(&rows.row[r]);
        for (size_t i = 0; i < row.len; i++) {
            EXPECT(row.ptr[i] != 0x01 && row.ptr[i] != '\r' && row.ptr[i] != '\n' && row.ptr[i] != 0x07);
        }
        EXPECT_EQ(str_find(row, STR("\xc2\x9b")), row.len);
    }
    buildinfo_rows_drop(&rows);
}

TEST(palette_row_fits_the_palette_columns) {
    str row = STR(BUILDINFO_PALETTE_ROW);
    size_t tab = str_find(row, STR("\t"));
    CHECK_LT(tab, row.len); // a row needs a name and an action
    str name = str_slice(row, 0, tab), action = str_slice(row, tab + 1, row.len);
    EXPECT_EQ(str_find(action, STR("\t")), action.len);
    EXPECT_STR_EQ(action, STR(BUILDINFO_PALETTE_ACTION));
    EXPECT_STR_EQ(action, STR("info"));
    EXPECT_STR_EQ(name, STR("info: Show this app's repo, build, install path and checkout"));
}

TEST(read_reports_the_running_executable) {
    struct timespec now;
    CHECK_EQ(timespec_get(&now, TIME_UTC), TIME_UTC);
    struct buildinfo_lines lines;
    buildinfo_read(now, alloc_heap(), &lines);
    struct buf reason;
    buf_init(&reason, alloc_heap());
    str installed = value(&lines, "Installed");
    EXPECT_EQ(buildinfo_os_stat(installed, &reason), BUILDINFO_OS_FOUND);
    EXPECT(str_ends_with(installed, STR("buildinfo_test.exe")) || str_ends_with(installed, STR("buildinfo_test")));
    buf_drop(&reason);
    buildinfo_lines_drop(&lines);
}

// A program run with --version alone answers with its release and nothing else runs; anything else
// is the program's own (PIPT-48).
TEST(answer_version_alone) {
    struct buf out;
    buf_init(&out, alloc_heap());
    const str version[] = {STR("--version")};
    CHECK(buildinfo_answer_version(version, 1, &out));
    struct buf want;
    buf_init(&want, alloc_heap());
    buf_put(&want, buildinfo_version());
    buf_put_byte(&want, '\n');
    EXPECT_STR_EQ(buf_str(&out), buf_str(&want));
    buf_drop(&want);
    const str other[][2] = {{STR("version")}, {STR("--version"), STR("x")}, {STR("run"), STR("--version")}};
    const size_t counts[] = {1, 2, 2};
    buf_clear(&out);
    EXPECT(!buildinfo_answer_version(nullptr, 0, &out));
    for (size_t i = 0; i < 3; i++) {
        EXPECT(!buildinfo_answer_version(other[i], counts[i], &out));
    }
    EXPECT_EQ(out.len, 0);
    buf_drop(&out);
}
