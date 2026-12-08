// The build's time: its stamp read, and the moment on Pacific clocks.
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

// Days since 1970-01-01 of a date in the proleptic Gregorian calendar (Howard Hinnant's
// days_from_civil).
static int64_t pacific_days(int64_t y, int m, int d) {
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

// The date of a day since 1970-01-01 (Hinnant's civil_from_days).
static void pacific_civil(int64_t z, int64_t *year, int *month, int *day) {
    z += 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    int64_t doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    *day = (int)(doy - (153 * mp + 2) / 5 + 1);
    *month = (int)(mp < 10 ? mp + 3 : mp - 9);
    *year = yoe + era * 400 + (*month <= 2);
}

static int64_t pacific_floor_div(int64_t a, int64_t b) {
    int64_t q = a / b;
    return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q;
}

// The day of the week, 0 for Sunday (1970-01-01 was a Thursday).
static int64_t pacific_weekday(int64_t days) {
    int64_t w = (days + 4) % 7;
    return w < 0 ? w + 7 : w;
}

// The day (since 1970-01-01) of the nth Sunday of a month.
static int64_t pacific_sunday(int64_t year, int month, int nth) {
    int64_t first = pacific_days(year, month, 1);
    return first + (7 - pacific_weekday(first)) % 7 + INT64_C(7) * (nth - 1);
}

struct buildinfo_wall buildinfo_pacific(int64_t seconds) {
    int64_t year;
    int month, day;
    pacific_civil(pacific_floor_div(seconds, pacific_day), &year, &month, &day);
    // 2 AM PST is 10:00 UTC; 2 AM PDT is 09:00 UTC. Both changes are months from a new year, so
    // the UTC year is the Pacific one.
    int64_t starts = pacific_sunday(year, 3, 2) * pacific_day + 10 * pacific_hour;
    int64_t ends = pacific_sunday(year, 11, 1) * pacific_day + 9 * pacific_hour;
    int64_t local = seconds - (seconds >= starts && seconds < ends ? 7 : 8) * pacific_hour;
    int64_t days = pacific_floor_div(local, pacific_day), of_day = local - days * pacific_day;
    struct buildinfo_wall w = {.hour = (int)(of_day / pacific_hour), .minute = (int)(of_day % pacific_hour / 60)};
    pacific_civil(days, &w.year, &w.month, &w.day);
    return w;
}

// ---- Reading the stamp

// The last moment the Rust's (jiff's) Timestamp held: the end of the year 9999. A stamp's
// seconds are never negative, and RFC 3339 has four digits of year, so nothing is earlier than
// its first.
static int64_t pacific_max(void) {
    return pacific_days(10000, 1, 1) * pacific_day - 1;
}

void buildinfo_quote(str s, struct buf *out) {
    static const char hex[] = "0123456789abcdef";
    buf_put_byte(out, '"');
    for (size_t i = 0; i < s.len; i++) {
        unsigned char c = (unsigned char)s.ptr[i];
        switch (c) {
        case '"': buf_put(out, STR("\\\"")); continue;
        case '\\': buf_put(out, STR("\\\\")); continue;
        case '\a': buf_put(out, STR("\\a")); continue;
        case '\b': buf_put(out, STR("\\b")); continue;
        case '\f': buf_put(out, STR("\\f")); continue;
        case '\n': buf_put(out, STR("\\n")); continue;
        case '\r': buf_put(out, STR("\\r")); continue;
        case '\t': buf_put(out, STR("\\t")); continue;
        case '\v': buf_put(out, STR("\\v")); continue;
        default: break;
        }
        if (c < 0x20 || c == 0x7f) {
            buf_put(out, STR("\\x"));
            buf_put_byte(out, hex[c >> 4]);
            buf_put_byte(out, hex[c & 0xf]);
            continue;
        }
        buf_put_byte(out, (char)c);
    }
    buf_put_byte(out, '"');
}

static bool pacific_digit(char c) {
    return c >= '0' && c <= '9';
}

// Go's RFC 3339 layout, and its elements in order.
static const str pacific_layout = STR("2006-01-02T15:04:05Z07:00");

// Go's "cannot parse" error: the value, the layout, what was left and the element it didn't fit.
static void pacific_cannot(str value, str rest, str element, struct error *err) {
    struct buf text;
    buf_init(&text, alloc_heap());
    buf_put(&text, STR("parsing time "));
    buildinfo_quote(value, &text);
    buf_put(&text, STR(" as "));
    buildinfo_quote(pacific_layout, &text);
    buf_put(&text, STR(": cannot parse "));
    buildinfo_quote(rest, &text);
    buf_put(&text, STR(" as "));
    buildinfo_quote(element, &text);
    error_set(err, "%.*s", (int)text.len, text.ptr);
    buf_drop(&text);
}

// Go's error with its own message after the value.
static void pacific_message(str value, const char *message, str extra, struct error *err) {
    struct buf text;
    buf_init(&text, alloc_heap());
    buf_put(&text, STR("parsing time "));
    buildinfo_quote(value, &text);
    buf_put(&text, str_from(message));
    if (extra.ptr != nullptr) {
        buildinfo_quote(extra, &text);
    }
    error_set(err, "%.*s", (int)text.len, text.ptr);
    buf_drop(&text);
}

// n digits at the front of *rest, read into *out and taken off it.
static bool pacific_number(str *rest, size_t n, int *out) {
    if (rest->len < n) {
        return false;
    }
    int v = 0;
    for (size_t i = 0; i < n; i++) {
        if (!pacific_digit(rest->ptr[i])) {
            return false;
        }
        v = v * 10 + (rest->ptr[i] - '0');
    }
    *out = v;
    *rest = str_slice(*rest, n, rest->len);
    return true;
}

static bool pacific_literal(str *rest, char c) {
    if (rest->len == 0 || rest->ptr[0] != c) {
        return false;
    }
    *rest = str_slice(*rest, 1, rest->len);
    return true;
}

static int pacific_month_days(int64_t year, int month) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return month == 2 && leap ? 29 : days[month - 1];
}

// Go's time.Parse(time.RFC3339, value).
STATUS static enum status pacific_rfc3339(str value, struct buildinfo_instant *at, struct error *err) {
    str rest = value;
    int year, month, day, hour, minute, second;
    const struct {
        char literal;   // a separator before the number, or 0
        str element;    // the layout's element, for the error
        int *number;
    } parts[] = {
        {0, STR("2006"), &year},   {'-', STR("01"), &month},  {'-', STR("02"), &day},
        {'T', STR("15"), &hour},   {':', STR("04"), &minute}, {':', STR("05"), &second},
    };
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; i++) {
        if (parts[i].literal != 0 && !pacific_literal(&rest, parts[i].literal)) {
            char sep[1] = {parts[i].literal};
            pacific_cannot(value, rest, (str){sep, 1}, err);
            return status_failed;
        }
        if (!pacific_number(&rest, parts[i].element.len, parts[i].number)) {
            pacific_cannot(value, rest, parts[i].element, err);
            return status_failed;
        }
        if (i == 1 && (month < 1 || month > 12)) {
            pacific_message(value, ": month out of range", (str){}, err);
            return status_failed;
        }
    }
    if (hour >= 24) {
        pacific_message(value, ": hour out of range", (str){}, err);
        return status_failed;
    }
    if (minute >= 60) {
        pacific_message(value, ": minute out of range", (str){}, err);
        return status_failed;
    }
    if (second >= 60) {
        pacific_message(value, ": second out of range", (str){}, err);
        return status_failed;
    }
    // A fraction after the seconds, which Go reads though the layout has none; past nine digits
    // the rest are dropped.
    int32_t nanos = 0;
    if (rest.len >= 2 && (rest.ptr[0] == '.' || rest.ptr[0] == ',') && pacific_digit(rest.ptr[1])) {
        size_t i = 1;
        int32_t scale = 100000000;
        for (; i < rest.len && pacific_digit(rest.ptr[i]); i++) {
            nanos += (rest.ptr[i] - '0') * scale;
            scale /= 10;
        }
        rest = str_slice(rest, i, rest.len);
    }
    int64_t offset = 0;
    if (pacific_literal(&rest, 'Z')) {
        offset = 0;
    } else {
        str zone = rest;
        int zh, zm;
        bool sign = rest.len > 0 && (rest.ptr[0] == '+' || rest.ptr[0] == '-');
        str after = sign ? str_slice(rest, 1, rest.len) : rest;
        if (!sign || !pacific_number(&after, 2, &zh) || !pacific_literal(&after, ':') ||
            !pacific_number(&after, 2, &zm)) {
            pacific_cannot(value, zone, STR("Z07:00"), err);
            return status_failed;
        }
        if (zh >= 24 || zm >= 60) {
            pacific_message(value, ": time zone offset out of range", (str){}, err);
            return status_failed;
        }
        offset = (int64_t)(zh * 60 + zm) * 60;
        if (rest.ptr[0] == '-') {
            offset = -offset;
        }
        rest = after;
    }
    if (rest.len > 0) {
        pacific_message(value, ": extra text: ", rest, err);
        return status_failed;
    }
    if (day < 1 || day > pacific_month_days(year, month)) {
        pacific_message(value, ": day out of range", (str){}, err);
        return status_failed;
    }
    *at = (struct buildinfo_instant){
        .seconds = pacific_days(year, month, day) * pacific_day + hour * pacific_hour + (int64_t)minute * 60 + second - offset,
        .nanos = nanos,
    };
    return status_ok;
}

STATUS enum status buildinfo_parse_built(str stamped, struct buildinfo_instant *at, struct error *err) {
    bool digits = stamped.len > 0;
    for (size_t i = 0; i < stamped.len && digits; i++) {
        digits = pacific_digit(stamped.ptr[i]);
    }
    if (!digits) {
        return pacific_rfc3339(stamped, at, err);
    }
    int64_t seconds = 0;
    for (size_t i = 0; i < stamped.len; i++) {
        if (ckd_mul(&seconds, seconds, 10) || ckd_add(&seconds, seconds, stamped.ptr[i] - '0')) {
            struct buf text;
            buf_init(&text, alloc_heap());
            buildinfo_quote(stamped, &text);
            error_set(err, "%.*s is not a time in Unix seconds", (int)text.len, text.ptr);
            buf_drop(&text);
            return status_failed;
        }
    }
    if (seconds > pacific_max()) {
        error_set(err, "%lld seconds after 1970 is past the year 9999", (long long)seconds);
        return status_failed;
    }
    *at = (struct buildinfo_instant){.seconds = seconds, .nanos = 0};
    return status_ok;
}
