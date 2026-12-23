# buildinfo

> A library of [ordos](https://forgejo.romaine.life/ix/ix): ordos is its consumer, and what ordos
> needs decides a change here.

What a world role was built from: its stamp (the release, its repository, the server, the commit
and when it was built), which the world hands it when it starts.

- `buildinfo_answer_version`: a role run with `--version` alone writes its release and returns, so
  every role carries the release it came from (PIPT-48).
- `buildinfo_read` and `buildinfo_panel`: the lines and layout of a terminal app's palette "info"
  panel: its repo and link, version, build time in Pacific time, where it runs from (the image the
  process mapped, so the `current` junction doesn't hide the release) and its checkout under
  `D:\repos`.
- `buildinfo_release_changed`: what a release changed for whoever uses ix, each change said once, in that panel's words.

The Go package `buildinfo` went (SES-1020): the only program importing it, ix/agent-guidance, is archived.
Its last state is the commit before the one that removed it; its tags stay where they are.

It joins at-home-tools' and agent-tools' `buildinfo` packages, which were one copy each,
until shared packages got repositories of their own
([AGT-85](https://openproject.home.romaine.life/wp/AGT-85),
[AHT-258](https://openproject.home.romaine.life/wp/AHT-258)).

## Using it

`include/buildinfo.h` is a component of the ix world (ORD-129, ORD-151). It replaced the Rust
crate, which is in this repository's history up to `f7f52f7`. A world component builds it in
through ix/builder, beside ix/base and ix/uniseg:

```c
#include "buildinfo.h"

// The world, before a role runs: its stamp, from the release's record.
buildinfo_use_stamp((struct buildinfo_given){.repo = repo, .server = server, .version = tag,
                                             .commit = commit, .built = built});

// A role's main: --version alone answers and returns.
struct buf out;
buf_init(&out, alloc_heap());
if (buildinfo_answer_version(args, count, &out)) {
    // write out, then return 0
}
```

| Go (gone) | C |
| --- | --- |
| `AnswerVersion(args, out) bool` | `buildinfo_answer_version(args, count, out)`, appending to a `struct buf` |
| `Version()`, `Tag()` | `buildinfo_version()`, `buildinfo_tag()`, and `buildinfo_repo()`, `buildinfo_server()`, `buildinfo_commit()`, `buildinfo_built()` |
| `Read(now) []Line` | `buildinfo_read(now, a, &lines)`, `now` a `struct timespec` from `timespec_get`; `buildinfo_lines_drop` |
| `PaletteRow`, `PaletteAction` | `BUILDINFO_PALETTE_ROW`, `BUILDINFO_PALETTE_ACTION` |
| `Panel(lines, width, height)` | `buildinfo_panel(lines, count, width, height, a, &rows)`, its widths and breaks from ix/uniseg; `buildinfo_rows_drop` |

What a later port relies on:

- **Its prefix is `buildinfo_`** (`BUILDINFO_` for macros and constants), in the `prefix` file.
  Text is base's `str`; owned text is base's `struct buf`, from the allocator the caller passes.
- **The world hands a role its stamp** with `buildinfo_use_stamp`, once, before the role runs (the
  Rust's `use_stamp` under its `launcher-stamp` feature). buildinfo reads no stamp when it
  compiles, so a release's new stamps recompile only what hands them over (ORD-71). The first call
  wins and later ones are ignored; it is safe from any thread. Before it, every value is a local
  build's.
- **Pacific time is ix/base's** (`date_us_pacific_offset`, base/dates.h): today's US rule, PST, and
  PDT from 2 AM on the second Sunday of March to 2 AM on the first Sunday of November. The Rust
  carried the whole IANA database (jiff's tzdb) to show one zone; buildinfo kept the rule itself
  until base had it (2026-12-19). A stamp from before 2007 shows by today's rule; none is that old.
- **`BUILD_TIME`** is read as Unix seconds or as RFC 3339 (ix/builder's stamp), in `src/built.c`. The
  calendar, RFC 3339, Pacific time and the date's words are ix/base's (`base/dates.h`).
- **It calls the OS through ix/platform** (kb c-world-platforms; its own `src/os.c` moved there on
  2026-12-19): the image this process mapped (`platform_image_file`: QueryFullProcessImageNameW on
  Windows; on Linux the file execve was given, resolved by realpath), whether a checkout's `.git`
  is there (`platform_path_stat`, as Go's os.Stat answers), and the path separator.

## Testing

The tests are `test/*.c`, on the builder's harness; the C suite
(pipeline-templates `suites/c`) builds them and runs them under the sanitizers on Windows and Linux.

## Shipping

The C is built into ix.exe by the world (kb c-world-birth-playbook), not taken by tag.
