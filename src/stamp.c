// The stamp the world gives a role, and the answers read from it.
#include "buildinfo_internal.h"
#include "buildinfo_record.h"

#include <stdatomic.h>

const str buildinfo_unstamped = STR("development build, not from CI");

// The given stamp, copied for the process's life. stamp_state is 0 until a stamp is given, 1
// while the first buildinfo_use_stamp copies it, and 2 once it is there to read.
static atomic_int stamp_state;
static struct buf stamp_repo, stamp_server, stamp_version, stamp_commit, stamp_built, stamp_record, stamp_doors;

static void stamp_keep(struct buf *b, str s) {
    buf_init(b, alloc_process());
    buf_put(b, s);
}

void buildinfo_use_stamp(struct buildinfo_given given) {
    int none = 0;
    if (!atomic_compare_exchange_strong(&stamp_state, &none, 1)) {
        return;
    }
    stamp_keep(&stamp_repo, given.repo);
    stamp_keep(&stamp_server, given.server);
    stamp_keep(&stamp_version, given.version);
    stamp_keep(&stamp_commit, given.commit);
    stamp_keep(&stamp_built, given.built);
    stamp_keep(&stamp_record, given.record);
    stamp_keep(&stamp_doors, given.doors);
    atomic_store_explicit(&stamp_state, 2, memory_order_release);
}

static bool stamp_given(void) {
    return atomic_load_explicit(&stamp_state, memory_order_acquire) == 2;
}

// A field of the given stamp, or empty before one is given.
static str stamp_field(const struct buf *b) {
    return stamp_given() ? buf_str(b) : (str){"", 0};
}

struct buildinfo_stamp buildinfo_current(void) {
    return (struct buildinfo_stamp){
        .repo = stamp_field(&stamp_repo),
        .server = stamp_field(&stamp_server),
        .version = stamp_field(&stamp_version),
        .built = stamp_field(&stamp_built),
        .record = stamp_field(&stamp_record),
        .doors = stamp_field(&stamp_doors),
    };
}

str buildinfo_tag(void) {
    return stamp_field(&stamp_version);
}

str buildinfo_version(void) {
    str tag = buildinfo_tag();
    return tag.len == 0 ? buildinfo_unstamped : tag;
}

str buildinfo_version_of(str repo) {
    struct buildinfo_number n;
    return buildinfo_record_find(buildinfo_record(), repo, &n) ? n.version : buildinfo_tag();
}

str buildinfo_repo(void) {
    return stamp_field(&stamp_repo);
}

str buildinfo_server(void) {
    return stamp_field(&stamp_server);
}

str buildinfo_commit(void) {
    return stamp_field(&stamp_commit);
}

str buildinfo_built(void) {
    return stamp_field(&stamp_built);
}

str buildinfo_record(void) {
    return stamp_field(&stamp_record);
}

str buildinfo_doors(void) {
    return stamp_field(&stamp_doors);
}

bool buildinfo_answer_version(const str *args, size_t count, struct buf *out) {
    if (count != 1 || !str_eq(args[0], STR("--version"))) {
        return false;
    }
    buf_put(out, buildinfo_version());
    buf_put_byte(out, '\n');
    return true;
}
