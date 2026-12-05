package buildinfo

import (
	"errors"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"github.com/rivo/uniseg"
)

var (
	fixture = stamp{"romaine-life/at-home-tools", "https://forgejo.romaine.life", "v1.0.90", "2026-11-02T23:14:00Z"}
	soon    = time.Date(2026, 11, 4, 23, 14, 0, 0, time.UTC)
)

func value(t *testing.T, lines []Line, label string) string {
	t.Helper()
	for _, l := range lines {
		if l.Label == label {
			return l.Value
		}
	}
	t.Fatalf("no %s line in %v", label, lines)
	return ""
}

func TestStampedBuildNamesItsRepoAndRelease(t *testing.T) {
	repos := t.TempDir()
	if err := os.MkdirAll(filepath.Join(repos, "at-home-tools", ".git"), 0o755); err != nil {
		t.Fatal(err)
	}
	lines := fixture.lines(`C:\tools\v1.0.90\activity.exe`, nil, repos, soon)
	want := map[string]string{
		"Repo":      "romaine-life/at-home-tools",
		"Link":      "https://forgejo.romaine.life/romaine-life/at-home-tools",
		"Version":   "v1.0.90",
		"Built":     "Nov 2, 3:14 PM Pacific (2 days ago)",
		"Installed": `C:\tools\v1.0.90\activity.exe`,
		"Checkout":  filepath.Join(repos, "at-home-tools"),
	}
	if len(lines) != len(want) {
		t.Fatalf("lines = %v", lines)
	}
	for label, expected := range want {
		if got := value(t, lines, label); got != expected {
			t.Errorf("%s = %q, want %q", label, got, expected)
		}
	}
}

func TestUnstampedBuildSaysSoRatherThanShowingBlanks(t *testing.T) {
	lines := stamp{}.lines(`C:\dev\activity.exe`, nil, t.TempDir(), soon)
	for _, label := range []string{"Repo", "Link", "Version", "Built"} {
		if got := value(t, lines, label); got != "development build, not from CI" {
			t.Errorf("%s = %q", label, got)
		}
	}
	if got := value(t, lines, "Checkout"); got == noCheckout || got == "" {
		t.Errorf("an unstamped build cannot know there is no checkout, but said %q", got)
	}
	for _, l := range lines {
		if strings.TrimSpace(l.Value) == "" {
			t.Errorf("%s is blank", l.Label)
		}
	}
}

func TestMissingAndUnreadableValuesAreStated(t *testing.T) {
	lines := fixture.lines("", errors.New("no module name"), t.TempDir(), soon)
	if got := value(t, lines, "Installed"); got != "could not be read: no module name" {
		t.Errorf("Installed = %q", got)
	}
	if got := value(t, lines, "Checkout"); got != "no checkout on this PC" {
		t.Errorf("Checkout = %q", got)
	}
	torn := fixture
	torn.built = "yesterday-ish"
	if got := value(t, torn.lines("x", nil, t.TempDir(), soon), "Built"); !strings.HasPrefix(got, "could not be read: ") {
		t.Errorf("Built = %q", got)
	}
	noServer := fixture
	noServer.serverURL = ""
	if got := value(t, noServer.lines("x", nil, t.TempDir(), soon), "Link"); got != unstamped {
		t.Errorf("Link = %q", got)
	}
}

func TestCheckoutAcceptsAWorktreeAndRequiresGit(t *testing.T) {
	repos := t.TempDir()
	dir := filepath.Join(repos, "at-home-tools")
	if err := os.Mkdir(dir, 0o755); err != nil {
		t.Fatal(err)
	}
	if got := checkout(fixture.repo, repos); got != noCheckout {
		t.Fatalf("a folder without .git is not a checkout: %q", got)
	}
	if err := os.WriteFile(filepath.Join(dir, ".git"), []byte("gitdir: elsewhere"), 0o644); err != nil {
		t.Fatal(err)
	}
	if got := checkout(fixture.repo, repos); got != dir {
		t.Fatalf("Checkout = %q", got)
	}
}

func TestBuiltIsPacificInPlainElapsedLanguage(t *testing.T) {
	for _, c := range []struct {
		built string
		now   time.Time
		want  string
	}{
		{"2026-07-04T19:00:00Z", time.Date(2026, 7, 4, 19, 0, 20, 0, time.UTC), "Jul 4, 12:00 PM Pacific (just now)"},
		{"2026-07-04T19:00:00Z", time.Date(2026, 7, 4, 19, 1, 0, 0, time.UTC), "Jul 4, 12:00 PM Pacific (1 minute ago)"},
		{"2026-07-04T19:00:00Z", time.Date(2026, 7, 4, 19, 59, 59, 0, time.UTC), "Jul 4, 12:00 PM Pacific (59 minutes ago)"},
		{"2026-12-04T20:00:00Z", time.Date(2026, 12, 4, 21, 0, 0, 0, time.UTC), "Dec 4, 12:00 PM Pacific (1 hour ago)"},
		{"2026-12-04T20:00:00Z", time.Date(2026, 12, 5, 19, 0, 0, 0, time.UTC), "Dec 4, 12:00 PM Pacific (23 hours ago)"},
		{"2026-12-04T20:00:00Z", time.Date(2026, 12, 5, 20, 0, 0, 0, time.UTC), "Dec 4, 12:00 PM Pacific (1 day ago)"},
		{"2025-12-04T20:00:00Z", time.Date(2026, 1, 4, 20, 0, 0, 0, time.UTC), "Dec 4, 2025, 12:00 PM Pacific (31 days ago)"},
	} {
		if got := builtAt(c.built, c.now); got != c.want {
			t.Errorf("builtAt(%s) = %q, want %q", c.built, got, c.want)
		}
	}
}

func TestPanelFitsAndKeepsItsClosingLine(t *testing.T) {
	lines := fixture.lines(`C:\Program Files\at-home\at-home-tools\v1.0.90\界👩‍💻.exe`, nil, t.TempDir(), soon)
	for _, size := range [][2]int{{1, 1}, {2, 3}, {12, 6}, {24, 8}, {40, 20}, {80, 24}, {200, 50}} {
		rows := Panel(lines, size[0], size[1])
		if len(rows) > size[1] {
			t.Fatalf("%v: %d rows", size, len(rows))
		}
		for _, row := range rows {
			if uniseg.StringWidth(row) > size[0] {
				t.Fatalf("%v overflow: %q", size, row)
			}
		}
		if last := rows[len(rows)-1]; last == "" {
			t.Fatalf("%v: no closing line in %q", size, rows)
		}
	}
	rows := Panel(lines, 80, 24)
	if rows[0] != "Info" || rows[len(rows)-1] != "Any key closes this" {
		t.Fatalf("%q", rows)
	}
	if !strings.HasPrefix(Panel(lines, 80, 4)[3], "Enlarge") {
		t.Fatal("a panel cut short must say so")
	}
}

func TestPanelWrapsLongValuesWithoutLosingThem(t *testing.T) {
	long := `C:\Program Files\at-home\at-home-tools\v1.0.90\activity.exe`
	rows := Panel([]Line{{"Installed", long}}, 30, 20)
	var joined strings.Builder
	for _, row := range rows[2 : len(rows)-2] {
		joined.WriteString(row[len("Installed  "):])
	}
	if joined.String() != long {
		t.Fatalf("%q", joined.String())
	}
}

func TestPanelCannotCarryTerminalControls(t *testing.T) {
	joined := strings.Join(Panel([]Line{{"Installed", "bad\x1b[31m\r\npath\a"}}, 80, 24), "\n")
	if strings.ContainsAny(joined, "\x1b\r\a") {
		t.Fatalf("%q", joined)
	}
}

func TestPaletteRowFitsThePaletteColumns(t *testing.T) {
	name, action, ok := strings.Cut(PaletteRow, "\t")
	if !ok || strings.Contains(action, "\t") {
		t.Fatalf("row %q needs exactly a name and an action", PaletteRow)
	}
	if action != "info" || name != "info: Show this app's repo, build, install path and checkout" {
		t.Fatalf("name %q action %q", name, action)
	}
}

func TestReadReportsTheRunningExecutable(t *testing.T) {
	lines := Read(time.Now())
	installed := value(t, lines, "Installed")
	if _, err := os.Stat(installed); err != nil {
		t.Fatalf("Installed %q is not this program: %v", installed, err)
	}
}

// A program run with --version alone answers with its release and nothing else runs;
// anything else is the program's own (PIPT-48).
func TestAnswerVersion(t *testing.T) {
	var out strings.Builder
	if !AnswerVersion([]string{"--version"}, &out) || out.String() != Version()+"\n" {
		t.Fatalf("--version answered %q", out.String())
	}
	for _, args := range [][]string{nil, {"version"}, {"--version", "x"}, {"run", "--version"}} {
		out.Reset()
		if AnswerVersion(args, &out) || out.Len() != 0 {
			t.Errorf("%q was taken as --version: %q", args, out.String())
		}
	}
}

func TestUseReplacesTheLinkersStampForEverythingThatReadsIt(t *testing.T) {
	before := Current()
	t.Cleanup(func() { Use(before) })

	Use(Stamp{"ordos/kb", "https://forgejo.romaine.life", "v1.0.12", "2026-12-03T09:00:00Z"})
	if got := Current(); got != (Stamp{"ordos/kb", "https://forgejo.romaine.life", "v1.0.12", "2026-12-03T09:00:00Z"}) {
		t.Fatalf("Current after Use = %+v", got)
	}
	if Version() != "v1.0.12" || Tag() != "v1.0.12" {
		t.Fatalf("Version %q, Tag %q after Use", Version(), Tag())
	}
	lines := Read(soon)
	if got := value(t, lines, "Repo"); got != "ordos/kb" {
		t.Fatalf("Repo line %q", got)
	}
	if got := value(t, lines, "Link"); got != "https://forgejo.romaine.life/ordos/kb" {
		t.Fatalf("Link line %q", got)
	}

	Use(Stamp{})
	if Version() != unstamped {
		t.Fatalf("an empty stamp reads %q, not a local build", Version())
	}
}
