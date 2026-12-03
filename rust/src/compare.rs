//! The panel side by side with the Go package (ATT-72). Go's `TestComparePanel` writes
//! generated lines and sizes and the Go's rows into `CMP_DIR`; this lays the same out and
//! prints how many it compared and every difference. With no `CMP_DIR` it returns at once,
//! so `cargo test` passes over it. README.md says how to run it.

use serde_json::Value;

use crate::{Line, panel};

#[test]
fn panel_as_go() {
    let Some(dir) = std::env::var("CMP_DIR").ok().filter(|d| !d.is_empty()) else {
        return;
    };
    let text = std::fs::read(format!("{dir}/go-panel.json")).unwrap();
    let cases: Vec<Value> = serde_json::from_slice(&text).unwrap();
    let strings = |v: &Value| -> Vec<String> {
        v.as_array()
            .map(|a| a.iter().map(|s| s.as_str().unwrap().to_string()).collect())
            .unwrap_or_default()
    };
    let mut diffs = 0;
    for c in &cases {
        let labels = strings(&c["labels"]);
        let values = strings(&c["values"]);
        let lines: Vec<Line> = labels
            .iter()
            .zip(&values)
            .map(|(l, v)| Line::new(l.as_str(), v.as_str()))
            .collect();
        // Go's Panel takes ints and lifts anything under 1 to 1.
        let size = |k: &str| c[k].as_i64().unwrap().max(1) as usize;
        let got = panel(&lines, size("width"), size("height"));
        let want = strings(&c["rows"]);
        if got != want {
            diffs += 1;
            if diffs <= 20 {
                println!(
                    "panel differs on {lines:?} at {}x{}\n  go:   {want:?}\n  rust: {got:?}",
                    c["width"], c["height"]
                );
            }
        }
    }
    println!("panel: {} cases, {diffs} differences", cases.len());
    assert_eq!(diffs, 0);
}

/// The Built and Checkout lines against the Go's answers in `rust/compare/lines.jsonl`,
/// which `rust/compare/record_lines_test.go` recorded from the Go package (it says how).
/// Built is compared everywhere; Checkout on Windows, where the answers were recorded.
#[test]
fn lines_as_go() {
    use std::time::{Duration, UNIX_EPOCH};

    let file = concat!(env!("CARGO_MANIFEST_DIR"), "/compare/lines.jsonl");
    let text = std::fs::read_to_string(file).unwrap();
    let repos = tempfile::tempdir().unwrap();
    std::fs::create_dir_all(repos.path().join("at-home-tools").join(".git")).unwrap();
    std::fs::create_dir_all(repos.path().join("filegit")).unwrap();
    std::fs::write(
        repos.path().join("filegit").join(".git"),
        "gitdir: elsewhere",
    )
    .unwrap();
    std::fs::create_dir_all(repos.path().join("nogit")).unwrap();
    let root = repos.path().display().to_string();
    let absent = repos.path().join("absent");

    let (mut compared, mut diffs) = (0, 0);
    for line in text.lines() {
        let c: Value = serde_json::from_str(line).unwrap();
        let field = |k: &str| c[k].as_str().unwrap_or("").to_string();
        let want = field("want");
        let got = match c["kind"].as_str().unwrap() {
            "built" => {
                let now = c["now"].as_i64().unwrap_or(0);
                let now = if now >= 0 {
                    UNIX_EPOCH + Duration::from_nanos(now as u64)
                } else {
                    UNIX_EPOCH - Duration::from_nanos(now.unsigned_abs())
                };
                crate::built_at(&field("stamped"), now)
            }
            _ if !cfg!(windows) => continue,
            "checkout" => crate::checkout(&field("repo"), repos.path()).replace(&root, "{repos}"),
            "checkout-absent" => crate::checkout(&field("repo"), &absent).replace(&root, "{repos}"),
            kind => panic!("a case of kind {kind}"),
        };
        compared += 1;
        if got != want {
            diffs += 1;
            if diffs <= 20 {
                println!("{line}\n  rust: {got:?}");
            }
        }
    }
    println!("lines: {compared} cases, {diffs} differences");
    assert_eq!(diffs, 0);
}
