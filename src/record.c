// The release's record (buildinfo_record.h): read, and made from the last one and what a build read of its program.
#include "buildinfo_record.h"
#include "buildinfo_internal.h"

#include <stdckdint.h>

#define RECORD_HEAD "ix-record 1\n"
// What comes before the numbers is filled up to this, or to twice, so the record is as long in the next release: genesis knows a release that
// changes nothing on the PCs by ix's bytes with the record blanked, and a record of another length would move what lies behind it.
#define RECORD_ROOM ((size_t)32 * 1024)

bool buildinfo_record_take(str *rest, struct buildinfo_number *out) {
    while (rest->len > 0) {
        str line = str_cut(rest, STR("\n"));
        if (!str_eq(str_cut(&line, STR(" ")), STR("number"))) {
            continue;
        }
        *out = (struct buildinfo_number){.repo = str_cut(&line, STR(" "))};
        out->version = str_cut(&line, STR(" "));
        out->before = str_cut(&line, STR(" "));
        out->ix = str_cut(&line, STR(" "));
        out->built = str_cut(&line, STR(" "));
        out->commit = str_cut(&line, STR(" "));
        str all = *rest;
        while (rest->len > 0 && !str_starts_with(*rest, STR("number ")) && !str_starts_with(*rest, STR("end"))) {
            (void)str_cut(rest, STR("\n"));
        }
        out->lines = str_slice(all, 0, all.len - rest->len);
        return true;
    }
    return false;
}

// A repo's own name, after its owner's: empty for a name with no owner.
static str record_own_name(str repo) {
    size_t slash = str_find(repo, STR("/"));
    return slash < repo.len ? str_slice(repo, slash + 1, repo.len) : STR("");
}

bool buildinfo_record_same(str a, str b) {
    str own = record_own_name(a);
    return str_eq(a, b) || (own.len > 0 && str_eq(own, record_own_name(b)));
}

bool buildinfo_record_find(str record, str repo, struct buildinfo_number *out) {
    for (int whole = 1; whole >= 0; whole--) {
        for (str rest = record; buildinfo_record_take(&rest, out);) {
            if (whole ? str_eq(out->repo, repo) : buildinfo_record_same(out->repo, repo)) {
                return true;
            }
        }
    }
    return false;
}

// The line of lines that starts with word and then name (or word alone, for no name): what follows.
static bool record_has(str lines, str word, str name, str *after) {
    while (lines.len > 0) {
        str line = str_cut(&lines, STR("\n"));
        if (str_eq(str_cut(&line, STR(" ")), word) && (name.len == 0 || str_eq(str_cut(&line, STR(" ")), name))) {
            *after = line;
            return true;
        }
    }
    return false;
}

// The version after this one: its last number, one up.
static bool record_up(str version, struct buf *out) {
    size_t at = version.len;
    uint64_t n = 0, tens = 1;
    bool over = false;
    while (at > 0 && version.ptr[at - 1] >= '0' && version.ptr[at - 1] <= '9') {
        uint64_t digit = 0;
        over |= ckd_mul(&digit, tens, (uint64_t)(version.ptr[at - 1] - '0')) || ckd_add(&n, n, digit) || ckd_mul(&tens, tens, 10u);
        at--;
    }
    if (at == version.len || at == 0 || over) {
        return false;
    }
    buf_format(out, "%.*s%llu", (int)at, version.ptr, (unsigned long long)n + 1);
    return true;
}

// The part line of lines for name, or for the same part under the owner it had (buildinfo_record_same): what follows.
static bool record_has_part(str lines, str name, str *after) {
    if (record_has(lines, STR("part"), name, after)) {
        return true;
    }
    while (lines.len > 0) {
        str line = str_cut(&lines, STR("\n"));
        if (str_eq(str_cut(&line, STR(" ")), STR("part")) && buildinfo_record_same(str_cut(&line, STR(" ")), name)) {
            *after = line;
            return true;
        }
    }
    return false;
}

// Which parts aren't what they were, into parts: their names, those that came and went with them. lines are this
// build's of one app or part, was the last's.
static void record_compare(str lines, str was, struct strs *parts) {
    for (int way = 0; way < 2; way++) {
        for (str rest = way == 0 ? lines : was; rest.len > 0;) {
            str line = str_cut(&rest, STR("\n")), after;
            if (!str_eq(str_cut(&line, STR(" ")), STR("part"))) {
                continue;
            }
            str name = str_cut(&line, STR(" "));
            bool there = record_has_part(way == 0 ? was : lines, name, &after);
            if (!there || (way == 0 && !str_eq(after, line))) {
                strs_push(parts, name);
            }
        }
    }
}

static bool record_holds(const struct strs *names, str name) {
    for (size_t i = 0; i < names->len; i++) {
        if (buildinfo_record_same(names->items[i], name)) {
            return true;
        }
    }
    return false;
}

// The commits behind a number, of the parts that changed in it: its own first, what was said for him before a title.
static void record_changes(str changes, str repo, const struct strs *parts, struct buf *out) {
    enum : size_t { most = 12 };
    static const str kinds[] = {STR("said"), STR("title")};
    size_t said = 0, more = 0, quiet = 0;
    for (size_t look = 0; look < 4; look++) {
        for (str rest = changes; rest.len > 0;) {
            str line = str_cut(&rest, STR("\n"));
            if (!str_eq(str_cut(&line, STR(" ")), STR("change"))) {
                continue;
            }
            str whose = str_cut(&line, STR(" ")), commit = str_cut(&line, STR(" ")), kind = str_cut(&line, STR(" "));
            if (!str_eq(kind, kinds[look / 2]) || str_eq(whose, repo) != (look % 2 == 0) || !record_holds(parts, whose)) {
                continue;
            }
            if (said == most) {
                more++;
                continue;
            }
            said++;
            buf_format(out, "change %.*s %.*s %.*s\n", (int)whose.len, whose.ptr, (int)commit.len, commit.ptr, (int)line.len, line.ptr);
        }
    }
    struct strs whose_quiet;
    strs_init(&whose_quiet, alloc_heap());
    for (str rest = changes; rest.len > 0;) {
        str line = str_cut(&rest, STR("\n"));
        if (str_eq(str_cut(&line, STR(" ")), STR("change"))) {
            str whose = str_cut(&line, STR(" "));
            (void)str_cut(&line, STR(" "));
            if (str_eq(str_cut(&line, STR(" ")), STR("nothing")) && record_holds(parts, whose)) {
                quiet++;
                if (!record_holds(&whose_quiet, whose)) {
                    strs_push(&whose_quiet, whose);
                }
            }
        }
    }
    if (quiet > 0) {
        buf_format(out, "quiet %zu", quiet);
        for (size_t i = 0; i < whose_quiet.len; i++) {
            buf_format(out, " %.*s", (int)whose_quiet.items[i].len, whose_quiet.items[i].ptr);
        }
        buf_put_byte(out, '\n');
    }
    if (more > 0) {
        buf_format(out, "more %zu\n", more);
    }
    strs_drop(&whose_quiet);
}

static void record_number(struct buf *out, const struct buildinfo_number *n) {
    const str words[] = {n->repo, n->version, n->before, n->ix, n->built, n->commit};
    buf_put(out, STR("number"));
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        buf_put_byte(out, ' ');
        buf_put(out, words[i].len > 0 ? words[i] : STR("-"));
    }
    buf_put_byte(out, '\n');
    buf_put(out, n->lines);
}

// The pieces' lines of one app or part: its name, whether it is an app, and its own lines.
static bool record_made(str *rest, str *repo, bool *app, str *lines) {
    while (rest->len > 0) {
        str line = str_cut(rest, STR("\n")), word = str_cut(&line, STR(" "));
        *repo = str_cut(&line, STR(" "));
        *app = str_eq(word, STR("app"));
        *lines = line;
        if (*app) {
            str all = *rest;
            while (rest->len > 0 && !str_starts_with(*rest, STR("app ")) && !str_starts_with(*rest, STR("own "))) {
                (void)str_cut(rest, STR("\n"));
            }
            *lines = str_slice(all, 0, all.len - rest->len);
            return true;
        }
        if (str_eq(word, STR("own"))) {
            return true;
        }
    }
    return false;
}

// Whether the pieces have this one as an app, whose own line says nothing then.
static bool record_is_app(str pieces, str repo) {
    str after;
    return record_has(pieces, STR("app"), repo, &after);
}

static void record_short(struct buf *out, str repo) { // a repo by its own name
    size_t slash = str_find(repo, STR("/"));
    buf_put(out, slash < repo.len ? str_slice(repo, slash + 1, repo.len) : repo);
}

enum status buildinfo_record_make(const struct buildinfo_record_from *from, struct buf *record, struct buf *said, struct error *err) {
    struct buildinfo_number was = {};
    str rest = from->last, after;
    bool numbered = from->version.len > 0, ok = true;
    if (numbered && !buildinfo_record_take(&rest, &was)) {
        error_set(err, "%.*s has no numbers to go on from: neither the ix before it nor the file `numbers` has any",
                  (int)from->version.len, from->version.ptr);
        return status_failed;
    }
    struct strs done, parts;
    strs_init(&done, alloc_heap());
    strs_init(&parts, alloc_heap());
    struct buf number, lines;
    buf_init(&number, alloc_heap());
    buf_init(&lines, alloc_heap());
    if (numbered) {
        buf_format(record, RECORD_HEAD "ix %.*s %.*s\n", (int)from->version.len, from->version.ptr, (int)from->built.len, from->built.ptr);
        for (rest = from->changes; rest.len > 0;) {
            str line = str_cut(&rest, STR("\n"));
            if (str_starts_with(line, STR("at ")) || str_starts_with(line, STR("change ")) || str_starts_with(line, STR("beside "))) {
                buf_put(record, line);
                buf_put_byte(record, '\n');
            }
        }
        do {
            buf_put_byte(record, ' ');
        } while ((record->len + 1) % RECORD_ROOM != 0);
        buf_put_byte(record, '\n');
    }
    str repo, made;
    bool app;
    for (rest = from->pieces; ok && record_made(&rest, &repo, &app, &made);) {
        // Only a repo has a number: not an outside library, nor the program's own part, which is ix.
        if (str_find(repo, STR("/")) == repo.len || (!app && record_is_app(from->pieces, repo))) {
            continue;
        }
        bool known = buildinfo_record_find(from->last, repo, &was);
        buf_clear(&lines);
        strs_drop(&parts);
        strs_init(&parts, alloc_heap());
        if (app) {
            buf_put(&lines, made);
            record_compare(made, known ? was.lines : STR(""), &parts);
        } else {
            buf_format(&lines, "own %.*s\n", (int)made.len, made.ptr);
            if (!known || !record_has(was.lines, STR("own"), STR(""), &after) || !str_eq(after, made)) {
                strs_push(&parts, repo);
            }
        }
        strs_push(&done, repo);
        if (parts.len == 0) {
            if (numbered) {
                was.repo = repo; // by its name now, should it have moved
                record_number(record, &was);
            }
            continue;
        }
        buf_clear(&number);
        if (numbered && !known) {
            buf_put(&number, STR("v0.1.0"));
        } else if (numbered && !record_up(was.version, &number)) {
            error_set(err, "%.*s's last number, %.*s, doesn't end in one to count on from", (int)repo.len, repo.ptr, (int)was.version.len,
                      was.version.ptr);
            ok = false;
        }
        if (app) {
            buf_put(said, STR("  "));
            record_short(said, repo);
            buf_format(said, "%s%.*s:", numbered ? " " : "", (int)number.len, number.ptr);
            for (size_t i = 0; i < parts.len; i++) {
                buf_put_byte(said, ' ');
                record_short(said, parts.items[i]);
            }
            buf_put_byte(said, '\n');
        }
        if (numbered) {
            record_changes(from->changes, repo, &parts, &lines);
            str commit = STR("-");
            (void)record_has(from->changes, STR("at"), repo, &commit);
            record_number(record, &(struct buildinfo_number){.repo = repo,
                                                             .version = buf_str(&number),
                                                             .before = known ? was.version : STR("-"),
                                                             .ix = from->version,
                                                             .built = from->built,
                                                             .commit = commit,
                                                             .lines = buf_str(&lines)});
        }
    }
    // One that the program takes nothing of now keeps its number, for when it does again.
    for (rest = from->last; numbered && buildinfo_record_take(&rest, &was);) {
        if (!record_holds(&done, was.repo)) {
            record_number(record, &was);
        }
    }
    if (numbered) {
        buf_put(record, STR("end\n"));
    }
    buf_drop(&lines);
    buf_drop(&number);
    strs_drop(&parts);
    strs_drop(&done);
    return ok ? status_ok : status_failed;
}
