// A wrong number can't be taken back: each goes up by one when its app or part changed, and not otherwise.
#include "buildinfo_record.h"

#include <test_harness.h>

static str version(const struct buf *record, str repo) {
    struct buildinfo_number n;
    return buildinfo_record_find(buf_str(record), repo, &n) ? n.version : STR("none");
}

TEST(a_number_goes_up_by_one_with_a_change_and_no_other_way) {
    struct error err = {};
    struct buf first, second, said, none;
    buf_init(&first, alloc_heap());
    buf_init(&second, alloc_heap());
    buf_init(&said, alloc_heap());
    buf_init(&none, alloc_heap());
    struct buildinfo_record_from from = {
        .last = STR("number ix/tuner v0.1.9 - - - c\nnumber ix/looper v3.6a.128 - - - c\nnumber ix/gone v0.2.4 - - - c\n"),
        .pieces = STR("own ix/core 9 aa\napp ix/looper\npart ix/core 5 l1\nneeds a microphone\napp ix/tuner\npart ix/core 7 t1\npart ix/tuner 2 u1\n"),
        .version = STR("v0.1.200"),
        .built = STR("2026-12-17T14:00:00Z")};
    CHECK(buildinfo_record_make(&from, &first, &said, &err) == status_ok);
    CHECK(str_eq(version(&first, STR("ix/tuner")), STR("v0.1.10")));
    CHECK(str_eq(version(&first, STR("ix/looper")), STR("v3.6a.129")));
    CHECK(str_eq(version(&first, STR("ix/core")), STR("v0.1.0"))); // it had none
    CHECK(str_eq(version(&first, STR("ix/gone")), STR("v0.2.4"))); // and one that isn't in it keeps its own

    from.last = buf_str(&first);
    from.version = STR("v0.1.201");
    from.pieces = STR("own ix/core 9 bb\napp ix/looper\npart ix/core 5 l1\nneeds a microphone\napp ix/tuner\npart ix/core 7 t2\npart ix/tuner 2 u1\n");
    from.changes = STR("at ix/core d\nchange ix/core d said It hears low notes\nchange ix/tuner e said Not this one\n");
    CHECK(buildinfo_record_make(&from, &second, &said, &err) == status_ok);
    CHECK(str_eq(version(&second, STR("ix/tuner")), STR("v0.1.11")));
    CHECK(str_eq(version(&second, STR("ix/looper")), STR("v3.6a.129")));
    CHECK(str_eq(version(&second, STR("ix/core")), STR("v0.1.1")));
    CHECK(str_find(buf_str(&second), STR("change ix/core d It hears low notes")) < second.len);
    CHECK(str_find(buf_str(&second), STR("Not this one")) == second.len);

    from.last = STR(""); // nothing to go on from: no number is made up
    CHECK(buildinfo_record_make(&from, &none, &said, &err) == status_failed);
    buf_drop(&none);
    buf_drop(&said);
    buf_drop(&second);
    buf_drop(&first);
}
