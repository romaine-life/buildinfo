// Package buildinfo is what a terminal app's palette "info" action shows: its
// repo and link, the build, where it runs from and its checkout on this PC.
package buildinfo

import (
	"errors"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path"
	"path/filepath"
	"strings"
	"time"
	_ "time/tzdata" // Pacific time on a PC with no Go installation
	"unicode"

	"github.com/rivo/uniseg"
)

// The release suite sets these with -ldflags -X, by the names it stamps every Go
// release with (pipeline-templates suites/go/build.mjs); a local build leaves them empty.
var buildRepo, buildServer, version, buildTime string

const (
	// PaletteAction is what termconsole.Palette returns for PaletteRow.
	PaletteAction = "info"
	// PaletteRow is a palette row: its searched name, a tab, then its action.
	PaletteRow = "info: Show this app's repo, build, install path and checkout\t" + PaletteAction

	unstamped  = "development build, not from CI"
	noCheckout = "no checkout on this PC"
	reposRoot  = `D:\repos`
)

// Line is one labelled value of the panel.
type Line struct{ Label, Value string }

type stamp struct{ repo, serverURL, version, built string }

// Stamp is what a release says about itself: its repo (owner/name), the server it was
// built from, its release tag, and when it was built (UTC, RFC 3339). An empty field
// is a local build's.
type Stamp struct{ Repo, Server, Version, Built string }

// Use makes s this process's stamp in place of the one the linker set. ordos calls it
// once, in a role's process, before the role runs (ATT-55): the world's one Go archive
// holds every Go role, so the linker's -X stamp could only be one value for all of
// them, and each ordos process runs exactly one role. Nothing else calls it.
func Use(s Stamp) {
	buildRepo, buildServer, version, buildTime = s.Repo, s.Server, s.Version, s.Built
}

// Current is this process's stamp: the linker's, or the one ordos gave its role.
func Current() Stamp { return Stamp{buildRepo, buildServer, version, buildTime} }

// Read returns the panel's lines as of now. A value that is missing or could
// not be read is stated in its line, so every line has text.
func Read(now time.Time) []Line {
	exe, err := executable()
	return stamp{buildRepo, buildServer, version, buildTime}.lines(exe, err, reposRoot, now)
}

// Version is the release CI stamped, or says this is a local build.
func Version() string { return or(version) }

// Tag is the release tag CI stamped (v1.0.<n>), empty for a local build.
func Tag() string { return version }

// AnswerVersion answers a program run with --version alone: it writes the release CI
// stamped, or that it is a local build, and says it did, for main to return. Every
// program built on it answers it, so each carries its release (PIPT-48).
func AnswerVersion(args []string, out io.Writer) bool {
	if len(args) != 1 || args[0] != "--version" {
		return false
	}
	fmt.Fprintln(out, Version())
	return true
}

func (s stamp) lines(exe string, exeErr error, repos string, now time.Time) []Line {
	link := ""
	if s.serverURL != "" && s.repo != "" {
		link = strings.TrimRight(s.serverURL, "/") + "/" + s.repo
	}
	return []Line{
		{"Repo", or(s.repo)},
		{"Link", or(link)},
		{"Version", or(s.version)},
		{"Built", builtAt(s.built, now)},
		{"Installed", installed(exe, exeErr)},
		{"Checkout", checkout(s.repo, repos)},
	}
}

func or(value string) string {
	if value == "" {
		return unstamped
	}
	return value
}

func unreadable(err error) string { return "could not be read: " + err.Error() }

func builtAt(stamped string, now time.Time) string {
	if stamped == "" {
		return unstamped
	}
	at, err := time.Parse(time.RFC3339, stamped)
	if err != nil {
		return unreadable(err)
	}
	pacific, err := time.LoadLocation("America/Los_Angeles")
	if err != nil {
		return unreadable(err)
	}
	local, layout := at.In(pacific), "Jan 2, 3:04 PM"
	if local.Year() != now.In(pacific).Year() {
		layout = "Jan 2, 2006, 3:04 PM"
	}
	return fmt.Sprintf("%s Pacific (%s)", local.Format(layout), elapsed(now.Sub(at)))
}

func elapsed(d time.Duration) string {
	switch {
	case d < time.Minute:
		return "just now"
	case d < time.Hour:
		return ago(int(d/time.Minute), "minute")
	case d < 24*time.Hour:
		return ago(int(d/time.Hour), "hour")
	}
	return ago(int(d/(24*time.Hour)), "day")
}

func ago(n int, unit string) string {
	if n == 1 {
		return "1 " + unit + " ago"
	}
	return fmt.Sprintf("%d %ss ago", n, unit)
}

func installed(exe string, err error) string {
	if err != nil {
		return unreadable(err)
	}
	return exe
}

func checkout(repo, repos string) string {
	if repo == "" {
		return "unknown: this build does not know its repo"
	}
	dir := filepath.Join(repos, path.Base(repo))
	_, err := os.Stat(filepath.Join(dir, ".git"))
	switch {
	case err == nil:
		return dir
	case errors.Is(err, fs.ErrNotExist):
		return noCheckout
	}
	return unreadable(err)
}

// Panel lays lines out as plain rows for a text area of this size, no row wider
// than width and no more rows than height. The last row says how to close it.
func Panel(lines []Line, width, height int) []string {
	width, height = max(1, width), max(1, height)
	column := 0
	for _, l := range lines {
		column = max(column, uniseg.StringWidth(l.Label)+2)
	}
	rows := []string{split("Info", width)[0], ""}
	for _, l := range lines {
		value := clean(l.Value)
		if width < column+16 {
			rows = append(rows, split(l.Label+": "+value, width)...)
			continue
		}
		label := l.Label + strings.Repeat(" ", column-uniseg.StringWidth(l.Label))
		for _, part := range split(value, width-column) {
			rows = append(rows, label+part)
			label = strings.Repeat(" ", column)
		}
	}
	rows = append(rows, "")
	closing := "Any key closes this"
	if len(rows)+1 > height {
		rows, closing = rows[:height-1], "Enlarge to read it all. Any key closes this"
	}
	return append(rows, split(closing, width)[0])
}

// clean keeps an error's text from moving the cursor or breaking a row.
func clean(s string) string {
	return strings.Map(func(r rune) rune {
		if unicode.IsControl(r) {
			return ' '
		}
		return r
	}, s)
}

func split(s string, width int) []string {
	var rows []string
	var row strings.Builder
	used := 0
	g := uniseg.NewGraphemes(s)
	for g.Next() {
		if used > 0 && used+g.Width() > width {
			rows = append(rows, row.String())
			row.Reset()
			used = 0
		}
		if g.Width() > width {
			row.WriteByte('?')
			used++
			continue
		}
		row.WriteString(g.Str())
		used += g.Width()
	}
	return append(rows, row.String())
}
