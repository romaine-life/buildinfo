//! The Go package's tests, carried over one for one, and the stamp's two time formats.

use super::*;
use std::time::{Duration, UNIX_EPOCH};

const FIXTURE: Stamp<'static> = Stamp {
    repo: "romaine-life/at-home-tools",
    server_url: "https://forgejo.romaine.life",
    version: "v1.0.90",
    built: "2026-11-02T23:14:00Z",
};

fn at(rfc3339: &str) -> SystemTime {
    let t: Timestamp = rfc3339.parse().unwrap();
    UNIX_EPOCH + Duration::from_secs(t.as_second() as u64)
}

fn soon() -> SystemTime {
    at("2026-11-04T23:14:00Z")
}

fn value<'a>(lines: &'a [Line], label: &str) -> &'a str {
    match lines.iter().find(|l| l.label == label) {
        Some(l) => &l.value,
        None => panic!("no {label} line in {lines:?}"),
    }
}

fn ok(exe: &str) -> Result<String, String> {
    Ok(exe.to_string())
}

#[test]
fn stamped_build_names_its_repo_and_release() {
    let repos = tempfile::tempdir().unwrap();
    std::fs::create_dir_all(repos.path().join("at-home-tools").join(".git")).unwrap();
    let lines = FIXTURE.lines(&ok(r"C:\tools\v1.0.90\activity.exe"), repos.path(), soon());
    let checkout = repos.path().join("at-home-tools").display().to_string();
    let want = [
        ("Repo", "romaine-life/at-home-tools"),
        (
            "Link",
            "https://forgejo.romaine.life/romaine-life/at-home-tools",
        ),
        ("Version", "v1.0.90"),
        ("Built", "Nov 2, 3:14 PM Pacific (2 days ago)"),
        ("Installed", r"C:\tools\v1.0.90\activity.exe"),
        ("Checkout", checkout.as_str()),
    ];
    assert_eq!(lines.len(), want.len(), "{lines:?}");
    for (label, expected) in want {
        assert_eq!(value(&lines, label), expected, "{label}");
    }
}

#[test]
fn unstamped_build_says_so_rather_than_showing_blanks() {
    let none = Stamp {
        repo: "",
        server_url: "",
        version: "",
        built: "",
    };
    let repos = tempfile::tempdir().unwrap();
    let lines = none.lines(&ok(r"C:\dev\activity.exe"), repos.path(), soon());
    for label in ["Repo", "Link", "Version", "Built"] {
        assert_eq!(
            value(&lines, label),
            "development build, not from CI",
            "{label}"
        );
    }
    let checkout = value(&lines, "Checkout");
    assert!(
        checkout != NO_CHECKOUT && !checkout.is_empty(),
        "an unstamped build cannot know there is no checkout, but said {checkout:?}"
    );
    for l in &lines {
        assert!(!l.value.trim().is_empty(), "{} is blank", l.label);
    }
}

#[test]
fn missing_and_unreadable_values_are_stated() {
    let repos = tempfile::tempdir().unwrap();
    let lines = FIXTURE.lines(&Err("no module name".to_string()), repos.path(), soon());
    assert_eq!(
        value(&lines, "Installed"),
        "could not be read: no module name"
    );
    assert_eq!(value(&lines, "Checkout"), "no checkout on this PC");
    let torn = Stamp {
        built: "yesterday-ish",
        ..FIXTURE
    };
    let built = torn.lines(&ok("x"), repos.path(), soon());
    assert!(
        value(&built, "Built").starts_with("could not be read: "),
        "{built:?}"
    );
    let no_server = Stamp {
        server_url: "",
        ..FIXTURE
    };
    let link = no_server.lines(&ok("x"), repos.path(), soon());
    assert_eq!(value(&link, "Link"), UNSTAMPED);
}

#[test]
fn checkout_accepts_a_worktree_and_requires_git() {
    let repos = tempfile::tempdir().unwrap();
    let dir = repos.path().join("at-home-tools");
    std::fs::create_dir(&dir).unwrap();
    assert_eq!(
        checkout(FIXTURE.repo, repos.path()),
        NO_CHECKOUT,
        "a folder without .git is not a checkout"
    );
    std::fs::write(dir.join(".git"), "gitdir: elsewhere").unwrap();
    assert_eq!(
        checkout(FIXTURE.repo, repos.path()),
        dir.display().to_string()
    );
}

#[test]
fn built_is_pacific_in_plain_elapsed_language() {
    for (built, now, want) in [
        (
            "2026-07-04T19:00:00Z",
            "2026-07-04T19:00:20Z",
            "Jul 4, 12:00 PM Pacific (just now)",
        ),
        (
            "2026-07-04T19:00:00Z",
            "2026-07-04T19:01:00Z",
            "Jul 4, 12:00 PM Pacific (1 minute ago)",
        ),
        (
            "2026-07-04T19:00:00Z",
            "2026-07-04T19:59:59Z",
            "Jul 4, 12:00 PM Pacific (59 minutes ago)",
        ),
        (
            "2026-12-04T20:00:00Z",
            "2026-12-04T21:00:00Z",
            "Dec 4, 12:00 PM Pacific (1 hour ago)",
        ),
        (
            "2026-12-04T20:00:00Z",
            "2026-12-05T19:00:00Z",
            "Dec 4, 12:00 PM Pacific (23 hours ago)",
        ),
        (
            "2026-12-04T20:00:00Z",
            "2026-12-05T20:00:00Z",
            "Dec 4, 12:00 PM Pacific (1 day ago)",
        ),
        (
            "2025-12-04T20:00:00Z",
            "2026-01-04T20:00:00Z",
            "Dec 4, 2025, 12:00 PM Pacific (31 days ago)",
        ),
    ] {
        assert_eq!(built_at(built, at(now)), want, "built_at({built})");
    }
}

// The Rust release suite stamps BUILD_TIME in Unix seconds; the Go builds stamped RFC 3339
// with milliseconds. Both name the same moment.
#[test]
fn built_reads_unix_seconds_and_go_milliseconds() {
    let now = at("2026-12-05T20:00:00Z");
    let want = "Dec 4, 12:00 PM Pacific (1 day ago)";
    assert_eq!(built_at("1796414400", now), want);
    assert_eq!(built_at("2026-12-04T20:00:00.000Z", now), want);
}

#[test]
fn panel_fits_and_keeps_its_closing_line() {
    let repos = tempfile::tempdir().unwrap();
    let lines = FIXTURE.lines(
        &ok("C:\\Program Files\\at-home\\at-home-tools\\v1.0.90\\界👩\u{200d}💻.exe"),
        repos.path(),
        soon(),
    );
    for (width, height) in [
        (1, 1),
        (2, 3),
        (12, 6),
        (24, 8),
        (40, 20),
        (80, 24),
        (200, 50),
    ] {
        let rows = panel(&lines, width, height);
        assert!(
            rows.len() <= height,
            "{width}x{height}: {} rows",
            rows.len()
        );
        for row in &rows {
            assert!(
                uniseg::string_width(row) <= width,
                "{width}x{height} overflow: {row:?}"
            );
        }
        assert!(
            !rows.last().unwrap().is_empty(),
            "{width}x{height}: no closing line in {rows:?}"
        );
    }
    let rows = panel(&lines, 80, 24);
    assert_eq!(rows[0], "Info");
    assert_eq!(rows.last().unwrap(), "Any key closes this");
    assert!(
        panel(&lines, 80, 4)[3].starts_with("Enlarge"),
        "a panel cut short must say so"
    );
}

#[test]
fn panel_wraps_long_values_without_losing_them() {
    let long = r"C:\Program Files\at-home\at-home-tools\v1.0.90\activity.exe";
    let rows = panel(&[Line::new("Installed", long)], 30, 20);
    let joined: String = rows[2..rows.len() - 2]
        .iter()
        .map(|row| &row["Installed  ".len()..])
        .collect();
    assert_eq!(joined, long);
}

#[test]
fn panel_cannot_carry_terminal_controls() {
    let joined = panel(&[Line::new("Installed", "bad\x1b[31m\r\npath\x07")], 80, 24).join("\n");
    assert!(!joined.contains(['\x1b', '\r', '\x07']), "{joined:?}");
}

#[test]
fn palette_row_fits_the_palette_columns() {
    let (name, action) = PALETTE_ROW
        .split_once('\t')
        .expect("a row needs a name and an action");
    assert!(
        !action.contains('\t'),
        "row {PALETTE_ROW:?} needs exactly a name and an action"
    );
    assert_eq!(action, PALETTE_ACTION);
    assert_eq!(action, "info");
    assert_eq!(
        name,
        "info: Show this app's repo, build, install path and checkout"
    );
}

#[test]
fn read_reports_the_running_executable() {
    let lines = read(SystemTime::now());
    let installed = value(&lines, "Installed");
    assert!(
        std::fs::metadata(installed).is_ok(),
        "Installed {installed:?} is not this program"
    );
}

// A program run with --version alone answers with its release and nothing else runs;
// anything else is the program's own (PIPT-48).
#[test]
fn answer_version_alone() {
    let mut out = Vec::new();
    assert!(answer_version(&["--version"], &mut out));
    assert_eq!(String::from_utf8(out).unwrap(), format!("{}\n", version()));
    let cases: [&[&str]; 4] = [
        &[],
        &["version"],
        &["--version", "x"],
        &["run", "--version"],
    ];
    for args in cases {
        let mut out = Vec::new();
        assert!(
            !answer_version(args, &mut out),
            "{args:?} was taken as --version"
        );
        assert!(out.is_empty(), "{args:?} wrote {out:?}");
    }
}

#[test]
fn path_base_is_gos() {
    for (path, want) in [
        ("romaine-life/at-home-tools", "at-home-tools"),
        ("at-home-tools", "at-home-tools"),
        ("a/b/", "b"),
        ("/", "/"),
        ("", "."),
    ] {
        assert_eq!(base(path), want, "{path:?}");
    }
}

// The Go test held the running image across a moved `current` junction: Installed names
// the release that is running, not where the junction points now.
#[cfg(windows)]
#[test]
fn installed_is_the_release_running_not_the_junction() {
    use std::process::Command;
    if let Ok(out) = std::env::var("BUILDINFO_EXECUTABLE_OUT") {
        // The helper, run as tool.exe through the junction.
        let first = executable().unwrap();
        std::fs::write(format!("{out}.first"), &first).unwrap();
        let deadline = std::time::Instant::now() + Duration::from_secs(20);
        while std::time::Instant::now() < deadline
            && std::fs::metadata(format!("{out}.moved")).is_err()
        {
            std::thread::sleep(Duration::from_millis(20));
        }
        std::fs::write(&out, executable().unwrap()).unwrap();
        return;
    }
    let root = tempfile::tempdir().unwrap();
    let me = std::env::current_exe().unwrap();
    for release in ["v1", "v2"] {
        std::fs::create_dir(root.path().join(release)).unwrap();
        std::fs::copy(&me, root.path().join(release).join("tool.exe")).unwrap();
    }
    let current = root.path().join("current");
    let junction = |target: &str| {
        let status = Command::new("cmd")
            .args(["/c", "mklink", "/J"])
            .arg(&current)
            .arg(root.path().join(target))
            .output()
            .unwrap();
        assert!(status.status.success(), "mklink: {status:?}");
    };
    junction("v1");
    let out = root.path().join("out").display().to_string();
    let mut child = Command::new(current.join("tool.exe"))
        .args([
            "--exact",
            "tests::installed_is_the_release_running_not_the_junction",
            "--test-threads=1",
        ])
        .env("BUILDINFO_EXECUTABLE_OUT", &out)
        .spawn()
        .unwrap();
    let deadline = std::time::Instant::now() + Duration::from_secs(15);
    while std::fs::metadata(format!("{out}.first")).is_err() {
        assert!(
            std::time::Instant::now() < deadline,
            "helper never reported"
        );
        std::thread::sleep(Duration::from_millis(20));
    }
    std::fs::remove_dir(&current).unwrap();
    junction("v2");
    std::fs::write(format!("{out}.moved"), "").unwrap();
    assert!(child.wait().unwrap().success());
    for file in [format!("{out}.first"), out.clone()] {
        let got = std::fs::read_to_string(&file).unwrap();
        assert!(
            got.ends_with(r"\v1\tool.exe"),
            "{file}: {got:?} does not name the running release"
        );
    }
}
