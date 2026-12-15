// The world hands a role its stamp before it runs (buildinfo_use_stamp): a test program of its own,
// since the stamp is the process's (the Rust's tests/given.rs).
#include "buildinfo.h"

#include <test_harness.h>

TEST(the_stamp_the_world_gives_is_the_one_every_reader_sees_and_the_first_one_stays) {
    EXPECT_STR_EQ(buildinfo_version(), STR("development build, not from CI"));
    EXPECT_EQ(buildinfo_tag().len, 0);
    buildinfo_use_stamp((struct buildinfo_given){
        .repo = STR("ix/tuimail"),
        .server = STR("https://forgejo.romaine.life"),
        .version = STR("v0.2.5.40"),
        .commit = STR("79f2529"),
        .built = STR("2026-12-05T08:00:00Z"),
    });
    buildinfo_use_stamp((struct buildinfo_given){.version = STR("v9")});
    EXPECT_STR_EQ(buildinfo_version(), STR("v0.2.5.40"));
    EXPECT_STR_EQ(buildinfo_tag(), STR("v0.2.5.40"));
    EXPECT_STR_EQ(buildinfo_repo(), STR("ix/tuimail"));
    EXPECT_STR_EQ(buildinfo_server(), STR("https://forgejo.romaine.life"));
    EXPECT_STR_EQ(buildinfo_commit(), STR("79f2529"));
    EXPECT_STR_EQ(buildinfo_built(), STR("2026-12-05T08:00:00Z"));

    struct buf out;
    buf_init(&out, alloc_heap());
    const str args[] = {STR("--version")};
    CHECK(buildinfo_answer_version(args, 1, &out));
    EXPECT_STR_EQ(buf_str(&out), STR("v0.2.5.40\n"));
    buf_drop(&out);

    struct timespec now;
    CHECK_EQ(timespec_get(&now, TIME_UTC), TIME_UTC);
    struct buildinfo_lines lines;
    buildinfo_read(now, alloc_heap(), &lines);
    EXPECT_STR_EQ(lines.line[0].label, STR("Repo"));
    EXPECT_STR_EQ(lines.line[0].value, STR("ix/tuimail"));
    EXPECT_STR_EQ(lines.line[1].label, STR("Link"));
    EXPECT_STR_EQ(lines.line[1].value, STR("https://forgejo.romaine.life/ix/tuimail"));
    EXPECT_STR_EQ(lines.line[2].label, STR("Version"));
    EXPECT_STR_EQ(lines.line[2].value, STR("v0.2.5.40"));
    buildinfo_lines_drop(&lines);
}
