//go:build record

// Records the Go package's Built and Checkout lines for the Rust crate's comparison
// (rust/src/compare.rs, lines_as_go). It is package buildinfo's own test, so it reaches
// builtAt and checkout: copy it beside buildinfo.go in a copy of the Go version to record
// from, then run there
//
//	CMP_LINES=<this folder>/lines.jsonl go test -tags record -run TestRecordLines .
//
// The record tag keeps it out of every other build and test.

package buildinfo

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

type lineCase struct {
	Kind    string `json:"kind"`
	Stamped string `json:"stamped,omitempty"`
	Now     int64  `json:"now,omitempty"`
	Repo    string `json:"repo,omitempty"`
	Want    string `json:"want"`
}

// The stamps: valid RFC 3339 times, then each of the first with every character in turn
// replaced, cut or doubled, then stamps no release writes. A stamp of digits alone is left
// out: the Rust crate reads it as Unix seconds, the form its release suite stamps.
var builtBases = []string{
	"2026-12-03T14:00:00Z",
	"2026-12-03T14:00:00-08:00",
	"2026-12-03T14:00:00.123456789+05:30",
	"2025-01-01T07:59:59Z",
	"2026-03-08T10:00:00Z",
	"2026-11-01T09:30:00.5Z",
	"0001-01-01T00:00:00Z",
	"1999-12-31T23:59:59+14:00",
}

var builtOdd = []string{
	"", "x", "é", "日本", "2026-12-03", "2026-12-03T14:00:00", "2026-13-03T14:00:00Z",
	"2026-02-30T00:00:00Z", "2026-02-29T00:00:00Z", "2024-02-29T00:00:00Z",
	"2026-12-03T24:00:00Z", "2026-12-03T14:60:00Z", "2026-12-03T14:00:61Z",
	"2026-12-03T14:00:00+25:00", "2026-12-03T14:00:00+01:60", "2026-12-03 14:00:00Z",
	"2026-12-03T14:00:00Zjunk", "2026-12-03T14:00:00.Z", "2026-12-03t14:00:00z",
	"2026-12-03T14:00:00,5Z", "2026-12-03T14:00:00.1234567891Z", "+2026-12-03T14:00:00Z",
	"-2026-12-03T14:00:00Z", "２026-12-03T14:00:00Z", "2026-12-03T14:00:00\x00Z",
	"\"2026\"", `2026\12`, "2026-12-03T14:00:00\t", " 2026-12-03T14:00:00Z",
	"2026-1-03T14:00:00Z", "2026-12-3T14:00:00Z", "2026-12-03T4:00:00Z",
	"2026-12-03T14:00:00+0800", "2026-12-03T14:00:00+08", "2026-12-03T14:00:00-00:00",
	"\x1b[31m", "\u00ad", "👍", "2026-12-03T14:00:00Z\u200b",
}

func builtStamps() []string {
	out := append([]string{}, builtBases...)
	seen := map[string]bool{}
	for _, s := range out {
		seen[s] = true
	}
	add := func(s string) {
		digits := s != "" && strings.Trim(s, "0123456789") == ""
		if !seen[s] && !digits {
			seen[s] = true
			out = append(out, s)
		}
	}
	base := builtBases[0]
	for i := range len(base) {
		for _, r := range []string{"", "0", "9", "-", ":", "T", "Z", "+", ".", "a", "é"} {
			add(base[:i] + r + base[i+1:])
		}
		add(base[:i] + base[i:i+1] + base[i:])
	}
	for _, s := range builtOdd {
		add(s)
	}
	return out
}

// Times the panel is read at, each against every stamp: around the first stamp (the
// elapsed wording at each boundary, and a build in the future), the next year, decades on.
func nows() []time.Time {
	at := time.Date(2026, 12, 3, 14, 0, 0, 0, time.UTC)
	var out []time.Time
	for _, d := range []time.Duration{
		0, 59*time.Second + 500*time.Millisecond, time.Minute, 59 * time.Minute,
		time.Hour, 23*time.Hour + 59*time.Minute, 24 * time.Hour, 47 * time.Hour,
		-time.Hour, 400 * 24 * time.Hour, 30 * 365 * 24 * time.Hour,
	} {
		out = append(out, at.Add(d))
	}
	return append(out, time.Date(2026, 12, 31, 23, 59, 59, 999999999, time.UTC),
		time.Date(2027, 1, 1, 8, 0, 0, 0, time.UTC))
}

// The checkouts: a folder holding a .git folder, one holding a .git file, one with none.
var checkoutRepos = []string{
	"", "romaine-life/at-home-tools", "at-home-tools", "a/b/at-home-tools/",
	"romaine-life/AT-HOME-TOOLS", "romaine-life/filegit", "romaine-life/nogit", "missing",
	"/", ".", "..", "romaine-life/..", "romaine-life/.", `romaine-life\at-home-tools`,
	"at-home-tools/../nogit", "x/at-home-tools/.", "a<b", "a|b", `a"b`, "a?b", "a*b",
	"a:b", "con", "nul", "trailing. ", "trailing.", "é", "日本", "x//y", "//",
	"romaine-life/at-home-tools//", "./at-home-tools", "C:", `C:\x`, "a\x00b",
}

func TestRecordLines(t *testing.T) {
	out := os.Getenv("CMP_LINES")
	if out == "" {
		t.Skip("CMP_LINES is not set")
	}
	repos := t.TempDir()
	must := func(err error) {
		if err != nil {
			t.Fatal(err)
		}
	}
	must(os.MkdirAll(filepath.Join(repos, "at-home-tools", ".git"), 0o755))
	must(os.MkdirAll(filepath.Join(repos, "filegit"), 0o755))
	must(os.WriteFile(filepath.Join(repos, "filegit", ".git"), []byte("gitdir: elsewhere"), 0o644))
	must(os.MkdirAll(filepath.Join(repos, "nogit"), 0o755))

	var cases []lineCase
	for _, s := range builtStamps() {
		for _, now := range nows() {
			cases = append(cases, lineCase{Kind: "built", Stamped: s, Now: now.UnixNano(), Want: builtAt(s, now)})
		}
	}
	for _, root := range []string{repos, filepath.Join(repos, "absent")} {
		for _, r := range checkoutRepos {
			want := strings.ReplaceAll(checkout(r, root), repos, "{repos}")
			kind := "checkout"
			if root != repos {
				kind = "checkout-absent"
			}
			cases = append(cases, lineCase{Kind: kind, Repo: r, Want: want})
		}
	}
	var b strings.Builder
	for _, c := range cases {
		line, err := json.Marshal(c)
		must(err)
		b.Write(line)
		b.WriteByte('\n')
	}
	must(os.WriteFile(out, []byte(b.String()), 0o644))
	t.Logf("%d cases", len(cases))
}
