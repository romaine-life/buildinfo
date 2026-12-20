// The Built line in Pacific time (base's date_us_pacific_offset): either side of each change, and a year's edge.
#include "buildinfo_internal.h"

#include <test_harness.h>

static struct buf built_out;

// The Built line of a stamp, read at now (Unix seconds).
static str built(const char *stamped, int64_t now) {
    buf_clear(&built_out);
    buildinfo_built_at(str_from(stamped), (struct timespec){.tv_sec = now}, &built_out);
    return buf_str(&built_out);
}

TEST(the_built_line_is_in_pacific_time_either_side_of_each_change) {
    buf_init(&built_out, alloc_heap());
    // 2026-03-08T10:00:00Z: 2 AM PST is 3 AM PDT.
    EXPECT_STR_EQ(built("1772963999", 1772964030), STR("Mar 8, 1:59 AM Pacific (just now)"));
    EXPECT_STR_EQ(built("1772964000", 1772964030), STR("Mar 8, 3:00 AM Pacific (just now)"));
    // 2026-11-01T09:00:00Z: 2 AM PDT is 1 AM PST.
    EXPECT_STR_EQ(built("1793523599", 1793523630), STR("Nov 1, 1:59 AM Pacific (just now)"));
    EXPECT_STR_EQ(built("2026-11-01T09:00:00Z", 1793523630), STR("Nov 1, 1:00 AM Pacific (just now)"));
    // 2027-01-01T07:30:00Z is still 2026 in Pacific time; twenty minutes on it is still, and an hour on it is 2027.
    EXPECT_STR_EQ(built("1798788600", 1798788600 + 1200), STR("Dec 31, 11:30 PM Pacific (20 minutes ago)"));
    EXPECT_STR_EQ(built("1798788600", 1798788600 + 3600), STR("Dec 31, 2026, 11:30 PM Pacific (1 hour ago)"));
    buf_drop(&built_out);
}
