// What buildinfo's files share with each other and with its tests.
#ifndef BUILDINFO_INTERNAL_H
#define BUILDINFO_INTERNAL_H

#include "buildinfo.h"

#include "base/dates.h"

#include <stdint.h>

// A value that is missing: a local build's.
extern const str buildinfo_unstamped;
// The Checkout line when the repository has no checkout here.
extern const str buildinfo_no_checkout;
// Where the checkouts are.
extern const str buildinfo_repos_root;

// ---- stamp.c

// The stamp's fields that Info shows, borrowed.
struct buildinfo_stamp {
    str repo;
    str server;
    str version;
    str built;
    str record;
    str doors;
};

// This process's stamp: the one the world gave its role, or a local build's (all empty).
struct buildinfo_stamp buildinfo_current(void);

// ---- lines.c

// Where the program runs from, or why that could not be read.
struct buildinfo_exe {
    bool ok;
    str text;
};

// The lines on the app of repo for a stamp, the running file exe, the checkouts' folder repos and now.
void buildinfo_stamp_lines(struct buildinfo_stamp stamp, str repo, struct buildinfo_exe exe, str repos,
                           struct timespec now, struct allocator *a, struct buildinfo_lines *out);
// The Built line's value: when, in Pacific time, and how long ago, in plain words.
void buildinfo_built_at(str stamped, struct timespec now, struct buf *out);
// The Checkout line's value: repos joined with the repo's name when it holds .git.
void buildinfo_checkout(str repo, str repos, struct buf *out);

// ---- pacific.c

// The build's time: Unix seconds, or RFC 3339 as ix/builder stamps BUILD_TIME (base's date_rfc3339_parse), in
// UTC. err says why not.
STATUS enum status buildinfo_parse_built(str stamped, struct date_moment *at, struct error *err);

// Pacific time's offset from UTC at a moment, in seconds, by today's US rule: PST (UTC-8), and PDT (UTC-7) from
// 2 AM on the second Sunday of March to 2 AM on the first Sunday of November.
int32_t buildinfo_pacific_offset(int64_t unix);

// ---- os.c, buildinfo's OS file (// house: os)

// The image this process mapped, appended to out; false with the system's reason in out instead.
bool buildinfo_os_executable(struct buf *out);

enum buildinfo_os_found {
    BUILDINFO_OS_FOUND,
    BUILDINFO_OS_MISSING,
    BUILDINFO_OS_FAILED,
};

// Whether path is there (a file or a folder). On BUILDINFO_OS_FAILED, why is appended to reason as
// Go's os.Stat words it: the call, the path and the system's reason.
enum buildinfo_os_found buildinfo_os_stat(str path, struct buf *reason);

// The OS's path separator.
char buildinfo_os_separator(void);

// For the tests: a folder made with those above it, a file written whole, and a folder removed
// with everything in it.
bool buildinfo_os_make_dirs(str path);
bool buildinfo_os_write(str path, str bytes);
void buildinfo_os_remove_tree(str path);

#endif
