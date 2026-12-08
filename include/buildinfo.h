// buildinfo: what a world role was built from. Its stamp (the release, its repository, the server,
// the commit and when it was built), the answer to `--version` alone (PIPT-48), and the lines and
// layout of a terminal app's palette "info" panel: its repo and link, version, build time in
// Pacific time, where it runs from and its checkout under D:\repos.
//
// The world hands each role its stamp when it starts (buildinfo_use_stamp); buildinfo reads none
// when it compiles, so a release's new stamps recompile only what hands them over (ORD-71). Until
// a stamp is given, every value is a local build's: empty, or "development build, not from CI".
//
// Text is ix/base's str. What buildinfo returns from the stamp lives as long as the process;
// buildinfo_read's lines and buildinfo_panel's rows are the caller's, given back with their drops.
#ifndef BUILDINFO_H
#define BUILDINFO_H

#include "base.h"

#include <stddef.h>
#include <time.h>

// What termconsole's palette returns for BUILDINFO_PALETTE_ROW.
#define BUILDINFO_PALETTE_ACTION "info"
// A palette row: its searched name, a tab, then its action.
#define BUILDINFO_PALETTE_ROW "info: Show this app's repo, build, install path and checkout\tinfo"

// What a release says about itself, as the world hands it to a role: its repo (owner/name), the
// server it was built from, its release tag, the commit the tag names, and when it was built (Unix
// seconds or RFC 3339). An empty field is a local build's.
struct buildinfo_given {
    str repo;
    str server;
    str version;
    str commit;
    str built;
};

// Makes given this process's stamp. The world calls it once, in a role's process, before the role
// runs; nothing else calls it. buildinfo keeps its own copy for the process's life. A second call
// keeps the first stamp. Safe from any thread.
void buildinfo_use_stamp(struct buildinfo_given given);

// The release CI stamped, or "development build, not from CI".
str buildinfo_version(void);
// The release tag CI stamped (v1.0.<n>); empty for a local build.
str buildinfo_tag(void);
// The repository this build is from (owner/name); empty for a local build.
str buildinfo_repo(void);
// The server this build's repository is on (https://forgejo.romaine.life); empty for a local build.
str buildinfo_server(void);
// The commit this build is from; empty for a local build.
str buildinfo_commit(void);
// When this build was made, as stamped (Unix seconds or RFC 3339); empty for a local build.
str buildinfo_built(void);

// Answers a program run with `--version` alone: when args is exactly that one word, appends the
// release and a newline to out and returns true, for the program to write out and return.
// Anything else is the program's own: nothing is appended and it returns false.
bool buildinfo_answer_version(const str *args, size_t count, struct buf *out);

// One labelled value of the panel.
struct buildinfo_line {
    str label;
    str value;
};

// The panel's lines: Repo, Link, Version, Built, Installed and Checkout. Each value's text is
// held in values, which buildinfo_lines_drop gives back.
enum : size_t { BUILDINFO_LINES = 6 };
struct buildinfo_lines {
    struct buildinfo_line line[BUILDINFO_LINES];
    struct buf values[BUILDINFO_LINES];
};

// The panel's lines as of now (timespec_get's TIME_UTC), from a. A value that is missing or could
// not be read is stated in its line, so every line has text.
void buildinfo_read(struct timespec now, struct allocator *a, struct buildinfo_lines *out);
void buildinfo_lines_drop(struct buildinfo_lines *lines);

// A panel's rows, each its own text.
struct buildinfo_rows {
    struct allocator *a;
    struct buf *row;
    size_t len;
    size_t cap;
};

// Lays count lines out as plain rows for a text area of this size, no row wider than width and no
// more rows than height (each at least 1). The last row says how to close it. out is filled from
// a; buildinfo_rows_drop gives it back.
void buildinfo_panel(const struct buildinfo_line *lines, size_t count, size_t width, size_t height,
                     struct allocator *a, struct buildinfo_rows *out);
void buildinfo_rows_drop(struct buildinfo_rows *rows);

#endif
