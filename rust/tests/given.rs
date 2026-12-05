//! ordos hands a role its stamp before it runs (use_stamp), in place of the one compiled
//! in; a test of its own, since the stamp is the process's.

use buildinfo::{Given, use_stamp};

#[test]
fn the_stamp_ordos_gives_is_the_one_every_reader_sees_and_the_first_one_stays() {
    use_stamp(Given {
        repo: "ordos/tuimail".into(),
        server: "https://forgejo.romaine.life".into(),
        version: "v0.2.5.40".into(),
        commit: "79f2529".into(),
        built: "2026-12-05T08:00:00Z".into(),
    });
    use_stamp(Given {
        version: "v9".into(),
        ..Given::default()
    });
    assert_eq!(buildinfo::version(), "v0.2.5.40");
    assert_eq!(buildinfo::tag(), "v0.2.5.40");
    assert_eq!(buildinfo::repo(), "ordos/tuimail");
    assert_eq!(buildinfo::server(), "https://forgejo.romaine.life");
    assert_eq!(buildinfo::commit(), "79f2529");
    assert_eq!(buildinfo::built(), "2026-12-05T08:00:00Z");
    let mut out = Vec::new();
    assert!(buildinfo::answer_version(&["--version"], &mut out));
    assert_eq!(String::from_utf8(out).unwrap(), "v0.2.5.40\n");
    let lines = buildinfo::read(std::time::SystemTime::now());
    let line = |label: &str| {
        lines
            .iter()
            .find(|l| l.label == label)
            .unwrap()
            .value
            .clone()
    };
    assert_eq!(line("Repo"), "ordos/tuimail");
    assert_eq!(line("Link"), "https://forgejo.romaine.life/ordos/tuimail");
    assert_eq!(line("Version"), "v0.2.5.40");
}
