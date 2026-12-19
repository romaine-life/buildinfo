// The build's time: its stamp read, and Pacific time's offset at a moment. The calendar, RFC 3339 and
// the wall clock are ix/base's (base/dates.h).
//
// Pacific time is today's US rule, written here (at-claude, 2026-12-08, ORD-151): the Rust carried
// the whole IANA database (jiff's bundled tzdb) to show one zone. A stamp from before the rule
// began in 2007 is shown by it too; a release stamp is never that old. If a second component needs
// time zones, the IANA data is pinned then.
#include "buildinfo_internal.h"

#include <stdckdint.h>

enum : int64_t {
    pacific_day = 86400,
    pacific_hour = 3600,
};

// The day (since 1970-01-01) of the nth Sunday of a month.
static int64_t pacific_sunday(int64_t year, int month, int nth) {
    int64_t first = date_days(year, month, 1);
    return first + (7 - date_weekday(first)) % 7 + INT64_C(7) * (nth - 1);
}

int32_t buildinfo_pacific_offset(int64_t unix) {
    int64_t year = date_wall_of((struct date_moment){.unix = unix}).year;
    // 2 AM PST is 10:00 UTC; 2 AM PDT is 09:00 UTC. Both changes are months from a new year, so
    // the UTC year is the Pacific one.
    int64_t starts = pacific_sunday(year, 3, 2) * pacific_day + 10 * pacific_hour;
    int64_t ends = pacific_sunday(year, 11, 1) * pacific_day + 9 * pacific_hour;
    return (int32_t)(unix >= starts && unix < ends ? -7 : -8) * (int32_t)pacific_hour;
}

// ---- Reading the stamp

// The last moment the Rust's (jiff's) Timestamp held: the end of the year 9999. A stamp's
// seconds are never negative, and RFC 3339 has four digits of year, so nothing is earlier than
// its first.
static int64_t pacific_max(void) {
    return date_days(10000, 1, 1) * pacific_day - 1;
}

STATUS enum status buildinfo_parse_built(str stamped, struct date_moment *at, struct error *err) {
    bool digits = stamped.len > 0;
    for (size_t i = 0; i < stamped.len && digits; i++) {
        digits = stamped.ptr[i] >= '0' && stamped.ptr[i] <= '9';
    }
    if (!digits) {
        // RFC 3339, as ix/builder stamps BUILD_TIME and the Go builds were stamped.
        if (!date_rfc3339_parse(stamped, at)) {
            error_set(err, "parsing time \"%.*s\": not RFC 3339 or Unix seconds", (int)stamped.len, stamped.ptr);
            return status_failed;
        }
        return status_ok;
    }
    int64_t seconds = 0;
    for (size_t i = 0; i < stamped.len; i++) {
        if (ckd_mul(&seconds, seconds, 10) || ckd_add(&seconds, seconds, stamped.ptr[i] - '0')) {
            error_set(err, "\"%.*s\" is not a time in Unix seconds", (int)stamped.len, stamped.ptr);
            return status_failed;
        }
    }
    if (seconds > pacific_max()) {
        error_set(err, "%lld seconds after 1970 is past the year 9999", (long long)seconds);
        return status_failed;
    }
    *at = (struct date_moment){.unix = seconds};
    return status_ok;
}
