package buildinfo

import (
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestExecutableHelper(t *testing.T) {
	out := os.Getenv("BUILDINFO_EXECUTABLE_OUT")
	if out == "" {
		return
	}
	first, err := executable()
	if err != nil {
		t.Fatal(err)
	}
	// The parent moves the junction once this file appears.
	if err := os.WriteFile(out+".first", []byte(first), 0o644); err != nil {
		t.Fatal(err)
	}
	for deadline := time.Now().Add(20 * time.Second); time.Now().Before(deadline); time.Sleep(20 * time.Millisecond) {
		if _, err := os.Stat(out + ".moved"); err == nil {
			break
		}
	}
	after, err := executable()
	if err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(out, []byte(after), 0o644); err != nil {
		t.Fatal(err)
	}
}

func junction(t *testing.T, link, target string) {
	t.Helper()
	if out, err := exec.Command("cmd", "/c", "mklink", "/J", link, target).CombinedOutput(); err != nil {
		t.Fatalf("mklink: %v: %s", err, out)
	}
}

func TestInstalledIsTheReleaseRunningNotTheJunction(t *testing.T) {
	root := t.TempDir()
	self, err := os.ReadFile(os.Args[0])
	if err != nil {
		t.Fatal(err)
	}
	for _, release := range []string{"v1", "v2"} {
		if err := os.Mkdir(filepath.Join(root, release), 0o755); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(filepath.Join(root, release, "tool.exe"), self, 0o755); err != nil {
			t.Fatal(err)
		}
	}
	current := filepath.Join(root, "current")
	junction(t, current, filepath.Join(root, "v1"))
	out := filepath.Join(root, "out")
	cmd := exec.Command(filepath.Join(current, "tool.exe"), "-test.run=^TestExecutableHelper$")
	cmd.Env = append(os.Environ(), "BUILDINFO_EXECUTABLE_OUT="+out)
	if err := cmd.Start(); err != nil {
		t.Fatal(err)
	}
	defer cmd.Wait()
	for deadline := time.Now().Add(15 * time.Second); ; time.Sleep(20 * time.Millisecond) {
		if _, err := os.Stat(out + ".first"); err == nil {
			break
		}
		if time.Now().After(deadline) {
			t.Fatal("helper never reported")
		}
	}
	if err := os.Remove(current); err != nil {
		t.Fatal(err)
	}
	junction(t, current, filepath.Join(root, "v2"))
	if err := os.WriteFile(out+".moved", nil, 0o644); err != nil {
		t.Fatal(err)
	}
	if err := cmd.Wait(); err != nil {
		t.Fatal(err)
	}
	for _, file := range []string{out + ".first", out} {
		got, err := os.ReadFile(file)
		if err != nil {
			t.Fatal(err)
		}
		if !strings.HasSuffix(string(got), `\v1\tool.exe`) {
			t.Fatalf("%s: %q does not name the running release", filepath.Base(file), got)
		}
	}
}
