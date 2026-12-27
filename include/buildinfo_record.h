// The record of what a release of ix is made of (ix.md 6): each app's and part's number, when it went up and why, and
// the fingerprints the next build compares itself with. It is in ix.exe alone, as text. ix/builder writes it, with
// this, from what it read of the program (its src/apps.c); the queue makes the tags from it; and Info is read from it.
//
// Its lines:
//   ix-record 1
//   ix <version> <built>
//   at <owner/repo> <commit>       where each part is in this release
//   change|beside <owner/repo> <commit> said|title|nothing <words>   each commit since the release before, as the build was given it:
//                                  what this release changed, whether a number goes up with it or not (an app's part that only the house runs has none)
//   (a line of blanks: up to here it is as long in each release, whatever was committed)
//   number <owner/repo> <version> <the one before> <the ix it came with> <built> <commit>
//     own <bytes> <fingerprint>    what the program takes of a part that is no app
//     part <name> <bytes> <fingerprint>   for an app, what it takes of each, its own among them
//     needs <words>
//     change <owner/repo> <commit> <words>
//     quiet <n> <owner/repo>...    so many more that he wouldn't notice, and whose
//     more <n>                     so many more that weren't said
//   end
#ifndef BUILDINFO_RECORD_H
#define BUILDINFO_RECORD_H

#include "base.h"

// One number of a record. Its texts are the record's.
struct buildinfo_number {
    str repo;
    str version;
    str before; // "-" for none
    str ix;     // the ix it came with: "-" in the numbers the count began from
    str built;
    str commit;
    str lines; // the rest, one a line
};
// Takes the next number off a record; false when there is none left. Start with the whole record.
bool buildinfo_record_take(str *rest, struct buildinfo_number *out);
// A number by its repo's whole name, else by its own name under another owner: a part that moved (anvil's six to ix,
// 2026-12-17) is the same part, and its number goes on from what a record before the move calls it.
bool buildinfo_record_find(str record, str repo, struct buildinfo_number *out);
// Whether two names are one part's: the same name, or the same own name under two owners.
bool buildinfo_record_same(str a, str b);

// What a build knows of the program it made.
struct buildinfo_record_from {
    str last;    // the record of the release before: what it is compared with, and its numbers go on from
    str pieces;  // ix/builder's, from its src/apps.c
    str changes; // since that release: `at <owner/repo> <commit>` for each part, and for each commit, the newest first,
                 // `change <owner/repo> <commit> said|title|nothing <words>`; `beside` for one that touches none of
                 // the part's code, but a test, a tool or a page: no number says it
    str version; // the release's: empty for any other build, which gets no numbers
    str built;
};
// The release's record into record, when it has a version, and into said a line for the build's log on each app that
// isn't what it was, with the parts that did it. Fails when there are no numbers to go on from.
STATUS enum status buildinfo_record_make(const struct buildinfo_record_from *from, struct buf *record, struct buf *said,
                                         struct error *err);

#endif
