// What buildinfo's files share with each other and with its tests.
#ifndef BUILDINFO_INTERNAL_H
#define BUILDINFO_INTERNAL_H

#include "buildinfo.h"

#include "base/dates.h"
#include "platform.h"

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

#endif
