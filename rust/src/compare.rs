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
