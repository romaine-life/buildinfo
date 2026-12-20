// The build's time: its stamp read. The calendar, RFC 3339, the wall clock and Pacific time (the US rule,
// date_us_pacific_offset) are ix/base's (base/dates.h).
#include "buildinfo_internal.h"

#include <stdckdint.h>

enum : int64_t {
    built_day = 86400,
};

// ---- Reading the stamp

// The last moment the Rust's (jiff's) Timestamp held: the end of the year 9999. A stamp's
// seconds are never negative, and RFC 3339 has four digits of year, so nothing is earlier than
// its first.
static int64_t built_max(void) {
    return date_days(10000, 1, 1) * built_day - 1;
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
    if (seconds > built_max()) {
        error_set(err, "%lld seconds after 1970 is past the year 9999", (long long)seconds);
        return status_failed;
    }
    *at = (struct date_moment){.unix = seconds};
    return status_ok;
}
