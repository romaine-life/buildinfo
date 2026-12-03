# buildinfo

What a home Go program was built from. The release suite stamps the release, its repository,
the Forgejo server and the build time into this package with `-ldflags -X`, by the names it
stamps every Go release with
([pipeline-templates](https://forgejo.romaine.life/romaine-life/pipeline-templates)'
`suites/go/build.mjs`); a local build leaves them empty and says so.

- `Version` and `Tag`: the release CI stamped (`Tag` is empty for a local build).
- `AnswerVersion`: a program run with `--version` alone writes its release and returns, so
  every program carries the release it came from (PIPT-48).
- `Read`: the lines of a terminal app's palette "info" panel: its repo and link, version,
  build time in Pacific time, where it runs from (the image the process mapped, so the
  `current` junction doesn't hide the release) and its checkout under `D:\repos`.

It joins at-home-tools' and agent-tools' `buildinfo` packages, which were one copy each,
until shared packages got repositories of their own
([AGT-85](https://openproject.home.romaine.life/wp/AGT-85),
[AHT-258](https://openproject.home.romaine.life/wp/AHT-258)).

## Using it

```text
require forgejo.romaine.life/romaine-life/buildinfo v0.1.1
```

```go
import "forgejo.romaine.life/romaine-life/buildinfo"

func main() {
    if buildinfo.AnswerVersion(os.Args[1:], os.Stdout) {
        return
    }
    ...
}
```

A program's `.goreleaser.yaml` stamps it:

```yaml
ldflags: >-
  -s -w
  {{ if isEnvSet "VERSION" }}-X forgejo.romaine.life/romaine-life/buildinfo.version={{ .Env.VERSION }}{{ end }}
```

**Rust** (`buildinfo`, by git tag): a Go module and a Rust crate (`rust/`), taken as
[logline](https://forgejo.romaine.life/romaine-life/logline) is. The Go goes when its last Go
user has converted ([ATT-52](https://openproject.home.romaine.life/wp/ATT-52)).

```toml
buildinfo = { git = "https://forgejo.romaine.life/romaine-life/buildinfo", tag = "v0.1.2" }
```

```rust
fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    if buildinfo::answer_version(&args, &mut std::io::stdout()) {
        return;
    }
}
```

| Go | Rust |
| --- | --- |
| `AnswerVersion(args, out) bool` | `answer_version(args, out) -> bool` |
| `Version()`, `Tag()` | `version()`, `tag()` |
| `Read(now) []Line` | `read(now: SystemTime) -> Vec<Line>` |
| `PaletteRow`, `PaletteAction` | `PALETTE_ROW`, `PALETTE_ACTION` |
| `Panel(lines, width, height)` | `panel(lines, width, height) -> Vec<String>`, its widths and breaks from the uniseg crate |

The crate reads the release's stamps when it compiles, from the environment the release
suite builds in: `VERSION`, `GITHUB_REPOSITORY`, `GITHUB_SERVER_URL` and `BUILD_TIME`. Nothing
needs stamping by hand. `BUILD_TIME` is read as Unix seconds (as the Rust release suite
stamps it) or as RFC 3339, exactly as Go's `time.Parse` took it.

Measured against the Go on 1,390 cases (build times, checkouts, odd stamps), the lines agree
on all but two kinds of stamp no release writes: a build time in the last day of year 9999
(past the Rust time library's range), and a time of digits alone, which Rust reads as Unix
seconds.

The panel's layout was compared on its own: 5,000 generated panels (labels and values of
wide, ambiguous and zero-width characters, emoji sequences, flags, keycaps, combining marks
and controls, at sizes from below 1 to 87 by 27), every row the same as Go's.
`compare_test.go` and `rust/src/compare.rs` run it when `CMP_DIR` names an empty folder:

```text
CMP_DIR=<folder> go test -run TestComparePanel .
CMP_DIR=<folder> cargo test panel_as_go -- --nocapture
```

## Testing

`go test ./...`; the panel's Windows tests run on Windows.

## Shipping

A library: the `release-module` topic in pipeline-templates' `fleet.json` tags each merge that
changes the code, and every fleet repository whose `go.mod` requires it gets a take-up.
Forgejo pushes it to its public GitHub copy, which `proxy.golang.org` serves to builds
outside CI.
