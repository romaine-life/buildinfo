// Tried only: a release in which no number goes up, of real commits, over the real last record.
#include "buildinfo.h"
#include "buildinfo_record.h"
#include <test_harness.h>
#include <stdio.h>
static const char last[] = "ix-record 1\n"
"ix v1.0.897 2026-12-27T10:11:29Z\n"
"at ix/ix 295803fdc123fb2c59379a40893e6961da1cfefa\n"
"at ix/automations aa8a4ea20557ebcf39d79e31fe15aab6c48c230f\n"
"at ix/git-read 26b042ae0078d2e965c3e9997b0d49016bcad816\n"
"at ix/house 4f9fa4124a775afeeb5be19f27fbe2e5ce20e37e\n"
"number ix/git-read v0.1.1 v0.1.0 v1.0.831 2026-12-26T21:14:33Z 26b042ae0078d2e965c3e9997b0d49016bcad816\n"
"own 53326 a50eee7ce93609790a345cfe5e795ad6\n"
"change ix/git-read 26b042ae0078d2e965c3e9997b0d49016bcad816 The repo tab looks as before, and says when a link's file isn't there. Its code moved, so a browser can show the same view. Not tried: a real PC.\n"
"number ix/automations v0.1.93 v0.1.92 v1.0.838 2026-12-26T22:51:14Z aa8a4ea20557ebcf39d79e31fe15aab6c48c230f\n"
"part ix 13 df854de21dc00698cbe907918141c471\n"
"part ix/automations 14310 b9066bdda287c198a8defde3b3fedadf\n"
"part ix/base 9729 ac4f362182616ad563fc2e5c63b1eda7\n"
"part ix/house 10 3ac612cf35a2441b4ce9fb731cb7214b\n"
"part ix/language 154062 7047f2de6d70d7a921b036d465ce8eaf\n"
"part ix/logline 213 e9ce089057c1337773414d2ca62fa6c8\n"
"part ix/platform 10391 c3bdcec3f713d97689108574c401c7d5\n"
"part ix/retry 1151 4e30bdc183ba2551a22ee8c1e94e8024\n"
"part ix/tui 82418 aaaab09ce4974e999eeb04bbf52c0887\n"
"part ix/uniseg 69548 ea43c516ccedcf5b1cf7e9a41e6b0ad1\n"
"part mimalloc 71933 92d859867181ed7d98c20c602a6e5974\n"
"change ix/language 26356bf9944570c91ee737948c4465a4d13758ef Tickets' tab takes clicks. Middle, right and Ctrl+click are ix's again in list views. A click on search's selected result opens it. Unread piped text is refused. Not tried: a real PC.\n"
"number ix/house v0.1.76 v0.1.75 v1.0.894 2026-12-27T09:24:59Z 4f9fa4124a775afeeb5be19f27fbe2e5ce20e37e\n"
"part ix 13 e7db29c3ab4d0832f44c858503427ca1\n"
"part ix/auth-client 151 f92d8378c7e696782ee493f7e519d253\n"
"part ix/base 2450 f8238096bb957f311f7852e73e15009f\n"
"part ix/house 10177 816e85658574c151b15db2ba7a07a849\n"
"part ix/platform 11172 e996745d16d2102685e5063720f79b99\n"
"change ix/house 4f9fa4124a775afeeb5be19f27fbe2e5ce20e37e When your PC can't reach enough of your other PCs to work, ix says so within seconds instead of waiting without a word. A change you type is kept until one is back. Not tried: real PCs.\n"
"end\n";
static const char pieces[] = "own ix/git-read 53326 a50eee7ce93609790a345cfe5e795ad6\n"
"app ix/automations\n"
"part ix 13 df854de21dc00698cbe907918141c471\n"
"part ix/automations 14310 b9066bdda287c198a8defde3b3fedadf\n"
"part ix/base 9729 ac4f362182616ad563fc2e5c63b1eda7\n"
"part ix/house 10 3ac612cf35a2441b4ce9fb731cb7214b\n"
"part ix/language 154062 7047f2de6d70d7a921b036d465ce8eaf\n"
"part ix/logline 213 e9ce089057c1337773414d2ca62fa6c8\n"
"part ix/platform 10391 c3bdcec3f713d97689108574c401c7d5\n"
"part ix/retry 1151 4e30bdc183ba2551a22ee8c1e94e8024\n"
"part ix/tui 82418 aaaab09ce4974e999eeb04bbf52c0887\n"
"part ix/uniseg 69548 ea43c516ccedcf5b1cf7e9a41e6b0ad1\n"
"part mimalloc 71933 92d859867181ed7d98c20c602a6e5974\n"
"app ix/house\n"
"part ix 13 e7db29c3ab4d0832f44c858503427ca1\n"
"part ix/auth-client 151 f92d8378c7e696782ee493f7e519d253\n"
"part ix/base 2450 f8238096bb957f311f7852e73e15009f\n"
"part ix/house 10177 816e85658574c151b15db2ba7a07a849\n"
"part ix/platform 11172 e996745d16d2102685e5063720f79b99\n";
static const char changes[] = "at ix/ix 1111111111111111111111111111111111111111\n"
"change ix/automations aa8a4ea20557ebcf39d79e31fe15aab6c48c230f title A lamp switched off by hand just after its room lit up stays off when ix is updated in that same half minute; before, the update lit it again. Not tried: a real lamp\n"
"change ix/spotify-player 48f808a528bcbd2f9dcf909173969a41bb4194a1 title Music: what plays is written down as it begins, so a PC that crashes right after leaves it playing on the other\n"
"change ix/git-read 7fbd900c84dc6cf87dd64fba9fde9c1464c7c0df title Two new parts for our repos in a browser. Nothing to see in ix. Not tried: the live cluster\n"
"change ix/repo-pages 5ed1ddf71b2bf7eddac7474bc8a5dcc0795da371 title Two new parts for our repos in a browser. Nothing to see in ix. Not tried: the live cluster\n"
"change ix/claude-tools 2d89119761de84bf0ec51028afb2ed3ca2239471 title Claude in ix keeps off Forgejo's second address, which comes next. Nothing to notice.\n"
"beside ix/house da780bbf1865bf31bbc81312ee1b670de4f6d7c5 title A tool for the day ix is dead: reads its last state into plain database files, without ix. Nothing changes in ix. Not tried: a real power cut, a failing disk.\n"
"beside ix/house 4356008e320b2cdf50c99775f0b4d3442c292735 title ix can fill Forgejo with its repos when the outside has to lead again: a tool on each PC, which nobody runs before that. Not tried: our own Forgejo.\n";
TEST(a_release_of_real_changes) {
    struct error err = {};
    struct buf record, said, text;
    buf_init(&record, alloc_heap());
    buf_init(&said, alloc_heap());
    buf_init(&text, alloc_heap());
    const struct buildinfo_record_from from = {.last = str_from(last), .pieces = str_from(pieces), .changes = str_from(changes), .version = STR("v1.0.898"), .built = STR("2026-12-27T11:00:00Z")};
    CHECK(buildinfo_record_make(&from, &record, &said, &err) == status_ok);
    buildinfo_release_changed(buf_str(&record), STR("v1.0.898"), &text);
    printf("T|numbers that went up: %zu bytes\n%.*s", said.len, (int)text.len, text.ptr);
    str rest = buf_str(&record);
    struct buildinfo_number n;
    while (buildinfo_record_take(&rest, &n)) {
        printf("T|%.*s %.*s of %.*s\n", (int)n.repo.len, n.repo.ptr, (int)n.version.len, n.version.ptr, (int)n.ix.len, n.ix.ptr);
    }
    (void)fflush(stdout);
    CHECK(false);
}
