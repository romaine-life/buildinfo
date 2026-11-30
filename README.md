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

## Testing

`go test ./...`; the panel's Windows tests run on Windows.

## Shipping

A library: the `release-module` topic in pipeline-templates' `fleet.json` tags each merge that
changes the code, and every fleet repository whose `go.mod` requires it gets a take-up.
Forgejo pushes it to its public GitHub copy, which `proxy.golang.org` serves to builds
outside CI.
