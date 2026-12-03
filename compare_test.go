// The Rust panel side by side with the Go (ATT-72): TestComparePanel writes generated lines
// and sizes and the Go's rows into CMP_DIR, for the Rust crate's compare test to lay out
// and compare. Skipped unless CMP_DIR is set; README.md says how to run it.

package buildinfo

import (
	"encoding/json"
	mrand "math/rand/v2"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

type panelCase struct {
	Labels []string `json:"labels"`
	Values []string `json:"values"`
	Width  int      `json:"width"`
	Height int      `json:"height"`
	Rows   []string `json:"rows"`
}

// Text whose width and breaks take uniseg's rules: wide and ambiguous characters, emoji
// sequences, flags, keycaps, combining marks, Hangul, zero-width and control characters.
var panelPieces = []string{
	"a", "Z", " ", "-", "/", `\`, ":", "v1.0.90", `C:\Program Files\at-home\`, "https://forgejo.romaine.life/romaine-life/x",
	"界", "日本語", "한글", "\u1100\u1161\u11a8", "é", "e\u0301", "a\u0308\u0301", "\u200b", "\u200d", "\ufe0f", "\u00ad",
	"👩\u200d💻", "👨\u200d👩\u200d👧\u200d👦", "🇺🇸", "🇯🇵🇺", "1\ufe0f\u20e3", "#\u20e3", "✈", "✈\ufe0f", "❤\ufe0f", "👍🏽",
	"\x1b[31m", "\r\n", "\t", "\x07", "\x00", "\u0085", "\u2028", "Ω", "½", "→", "\U0001F9D1\u200d\U0001F91D\u200d\U0001F9D1",
	"ｱ", "Ａ", "\u0e01\u0e33", "\u0915\u094d\u0937", "\U00020000", "\ue000", "\ufffd",
}

func panelText(r *mrand.Rand, most int) string {
	var b strings.Builder
	for n := r.IntN(most + 1); n > 0; n-- {
		b.WriteString(panelPieces[r.IntN(len(panelPieces))])
	}
	return b.String()
}

func TestComparePanel(t *testing.T) {
	dir := os.Getenv("CMP_DIR")
	if dir == "" {
		t.Skip("CMP_DIR is not set")
	}
	r := mrand.New(mrand.NewPCG(72, 52))
	labels := []string{"Repo", "Version", "Built", "Installed", "Checkout", "Link", "界面", "👩\u200d💻", ""}
	var cases []panelCase
	for range 5000 {
		c := panelCase{Width: r.IntN(90) - 2, Height: r.IntN(30) - 2}
		for n := r.IntN(6); n > 0; n-- {
			label := labels[r.IntN(len(labels))]
			if r.IntN(5) == 0 {
				label = panelText(r, 3)
			}
			c.Labels = append(c.Labels, label)
			c.Values = append(c.Values, panelText(r, 12))
		}
		var lines []Line
		for i := range c.Labels {
			lines = append(lines, Line{Label: c.Labels[i], Value: c.Values[i]})
		}
		c.Rows = Panel(lines, c.Width, c.Height)
		cases = append(cases, c)
	}
	b, err := json.Marshal(cases)
	if err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(dir, "go-panel.json"), b, 0o644); err != nil {
		t.Fatal(err)
	}
	t.Logf("panel: %d cases", len(cases))
}
