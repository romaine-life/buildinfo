//! What a home program was built from, as the Go package
//! `forgejo.romaine.life/romaine-life/buildinfo` gives it: the release CI stamped, the
//! answer to `--version` alone (PIPT-48), and the lines and layout of a terminal app's
//! palette "info" panel: its repo and link, version, build time in Pacific time, where it
//! runs from and its checkout under `D:\repos`.
//!
//! The release suite stamps a build through the environment it compiles in, which this
//! crate reads at compile time: `VERSION` (the release, `v1.0.<n>`), `GITHUB_REPOSITORY`
//! and `GITHUB_SERVER_URL` (the repository and its Forgejo server) and `BUILD_TIME` (Unix
//! seconds, or an RFC 3339 time as the Go builds were stamped). A local build has none of
//! them and says so.

use std::io::{self, Write};
use std::path::Path;
use std::time::SystemTime;

use jiff::Timestamp;
use jiff::tz::TimeZone;

mod gotime;
#[cfg(test)]
mod tests;

#[cfg(test)]
mod compare;

/// What `termconsole`'s palette returns for [`PALETTE_ROW`].
pub const PALETTE_ACTION: &str = "info";
/// A palette row: its searched name, a tab, then its action.
pub const PALETTE_ROW: &str = "info: Show this app's repo, build, install path and checkout\tinfo";

const UNSTAMPED: &str = "development build, not from CI";
const NO_CHECKOUT: &str = "no checkout on this PC";
const REPOS_ROOT: &str = r"D:\repos";

/// The stamps, read when this crate compiles, so from the program's own build. An empty
/// value is no stamp, as an empty `-X` was in Go.
const STAMP: Stamp<'static> = Stamp {
    repo: stamped(option_env!("GITHUB_REPOSITORY")),
    server_url: stamped(option_env!("GITHUB_SERVER_URL")),
    version: stamped(option_env!("VERSION")),
    built: stamped(option_env!("BUILD_TIME")),
};

const fn stamped(value: Option<&'static str>) -> &'static str {
    match value {
        Some(value) => value,
        None => "",
    }
}

/// One labelled value of the panel.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Line {
    pub label: String,
    pub value: String,
}

impl Line {
    pub fn new(label: impl Into<String>, value: impl Into<String>) -> Line {
        Line {
            label: label.into(),
            value: value.into(),
        }
    }
}

#[derive(Clone, Copy, Debug)]
struct Stamp<'a> {
    repo: &'a str,
    server_url: &'a str,
    version: &'a str,
    built: &'a str,
}

/// The panel's lines as of `now`. A value that is missing or could not be read is stated
/// in its line, so every line has text.
pub fn read(now: SystemTime) -> Vec<Line> {
    STAMP.lines(&executable(), Path::new(REPOS_ROOT), now)
}

/// The release CI stamped, or that this is a local build.
pub fn version() -> &'static str {
    or(STAMP.version)
}

/// The release tag CI stamped (`v1.0.<n>`), empty for a local build.
pub fn tag() -> &'static str {
    STAMP.version
}

/// Answers a program run with `--version` alone: it writes the release CI stamped, or that
/// it is a local build, and says it did, for `main` to return. Every program built on it
/// answers it, so each carries its release (PIPT-48).
pub fn answer_version<S: AsRef<str>>(args: &[S], out: &mut dyn Write) -> bool {
    if args.len() != 1 || args[0].as_ref() != "--version" {
        return false;
    }
    // Go's Fprintln: a failed write is not the caller's concern.
    let _ = writeln!(out, "{}", version());
    true
}

impl Stamp<'_> {
    fn lines(&self, exe: &Result<String, String>, repos: &Path, now: SystemTime) -> Vec<Line> {
        let link = if !self.server_url.is_empty() && !self.repo.is_empty() {
            format!("{}/{}", self.server_url.trim_end_matches('/'), self.repo)
        } else {
            String::new()
        };
        vec![
            Line::new("Repo", or(self.repo)),
            Line::new("Link", or(&link)),
            Line::new("Version", or(self.version)),
            Line::new("Built", built_at(self.built, now)),
            Line::new("Installed", installed(exe)),
            Line::new("Checkout", checkout(self.repo, repos)),
        ]
    }
}

fn or(value: &str) -> &str {
    if value.is_empty() { UNSTAMPED } else { value }
}

fn unreadable(err: &str) -> String {
    format!("could not be read: {err}")
}

/// The build's time: Unix seconds, as the Rust release suite stamps `BUILD_TIME`, or RFC
/// 3339, as the Go builds were stamped.
fn parse_built(stamped: &str) -> Result<Timestamp, String> {
    if !stamped.is_empty() && stamped.bytes().all(|b| b.is_ascii_digit()) {
        let seconds: i64 = stamped
            .parse()
            .map_err(|_| format!("{stamped:?} is not a time in Unix seconds"))?;
        return Timestamp::from_second(seconds).map_err(|e| e.to_string());
    }
    let (seconds, nanos) = gotime::parse_rfc3339(stamped)?;
    Timestamp::new(seconds, nanos).map_err(|e| e.to_string())
}

fn built_at(stamped: &str, now: SystemTime) -> String {
    if stamped.is_empty() {
        return UNSTAMPED.to_string();
    }
    let at = match parse_built(stamped) {
        Ok(at) => at,
        Err(err) => return unreadable(&err),
    };
    let pacific = match TimeZone::get("America/Los_Angeles") {
        Ok(zone) => zone,
        Err(err) => return unreadable(&err.to_string()),
    };
    let now = match Timestamp::try_from(now) {
        Ok(now) => now,
        Err(err) => return unreadable(&err.to_string()),
    };
    let local = at.to_zoned(pacific.clone());
    // Go's "Jan 2, 3:04 PM", with ", 2006" after the day when the year isn't this one; Go
    // writes a year before 1 as -0001, at least four digits after its sign.
    let mut shown = local.strftime("%b %-d").to_string();
    if local.year() != now.to_zoned(pacific).year() {
        let year = i32::from(local.year());
        let sign = if year < 0 { "-" } else { "" };
        shown.push_str(&format!(", {sign}{:04}", year.unsigned_abs()));
    }
    shown.push_str(&local.strftime(", %-I:%M %p").to_string());
    let elapsed_seconds = now.as_second() - at.as_second();
    // Go's Sub keeps nanoseconds, so a build 59.5 seconds ago is under a minute, and
    // holds them in an int64, so a gap past about 292 years reads as that much.
    let elapsed_nanos = (i128::from(elapsed_seconds) * 1_000_000_000
        + i128::from(now.subsec_nanosecond() - at.subsec_nanosecond()))
    .clamp(i128::from(i64::MIN), i128::from(i64::MAX));
    format!("{shown} Pacific ({})", elapsed(elapsed_nanos))
}

fn elapsed(nanos: i128) -> String {
    const MINUTE: i128 = 60 * 1_000_000_000;
    const HOUR: i128 = 60 * MINUTE;
    const DAY: i128 = 24 * HOUR;
    if nanos < MINUTE {
        "just now".to_string()
    } else if nanos < HOUR {
        ago(nanos / MINUTE, "minute")
    } else if nanos < DAY {
        ago(nanos / HOUR, "hour")
    } else {
        ago(nanos / DAY, "day")
    }
}

fn ago(n: i128, unit: &str) -> String {
    if n == 1 {
        format!("1 {unit} ago")
    } else {
        format!("{n} {unit}s ago")
    }
}

fn installed(exe: &Result<String, String>) -> String {
    match exe {
        Ok(exe) => exe.clone(),
        Err(err) => unreadable(err),
    }
}

fn checkout(repo: &str, repos: &Path) -> String {
    if repo.is_empty() {
        return "unknown: this build does not know its repo".to_string();
    }
    let dir = join(&repos.display().to_string(), base(repo));
    let git = join(&dir, ".git");
    match stat(&git) {
        Ok(()) => dir,
        Err(err) if err.kind() == io::ErrorKind::NotFound => NO_CHECKOUT.to_string(),
        Err(err) => unreadable(&format!("{STAT_OP} {git}: {}", reason(&err))),
    }
}

/// Go's `filepath.Join` of an absolute folder and one name: joined, then cleaned of `.`,
/// `..` and doubled separators, as `filepath.Clean` does.
fn join(dir: &str, name: &str) -> String {
    let sep = std::path::MAIN_SEPARATOR;
    let is_sep = |c: char| c == '/' || (cfg!(windows) && c == '\\');
    let joined = format!("{dir}{sep}{name}");
    // The volume (`D:` or a share) stays as it is; only the path after it is cleaned.
    let volume_len = volume(&joined);
    let (volume, path) = joined.split_at(volume_len);
    let rooted = path.starts_with(is_sep);
    let mut parts: Vec<&str> = Vec::new();
    for part in path.split(is_sep) {
        match part {
            "" | "." => {}
            ".." => match parts.last() {
                Some(&last) if last != ".." => {
                    parts.pop();
                }
                _ if rooted => {}
                _ => parts.push(".."),
            },
            part => parts.push(part),
        }
    }
    let body = parts.join(&sep.to_string());
    let volume = volume.replace('/', &sep.to_string());
    match (rooted, body.is_empty()) {
        (true, _) => format!("{volume}{sep}{body}"),
        (false, true) => format!("{volume}."),
        (false, false) => format!("{volume}{body}"),
    }
}

/// The length of a path's volume name: `D:` on Windows, or `\\server\share`; none on Unix.
fn volume(path: &str) -> usize {
    if !cfg!(windows) {
        return 0;
    }
    let b = path.as_bytes();
    if b.len() >= 2 && b[1] == b':' && b[0].is_ascii_alphabetic() {
        return 2;
    }
    let is_sep = |c: u8| c == b'/' || c == b'\\';
    if b.len() >= 2 && is_sep(b[0]) && is_sep(b[1]) {
        // \\server\share: up to the separator after the share.
        let mut seps = 0;
        for (i, &c) in b.iter().enumerate().skip(2) {
            if is_sep(c) {
                seps += 1;
                if seps == 2 {
                    return i;
                }
            }
        }
        return b.len();
    }
    0
}

/// Whether `path` exists, asked as Go's `os.Stat` asks Windows: its attributes, then
/// (for a file another process holds or a link) a handle to it. A short path is passed as
/// it is, without the `\\?\` prefix Rust's own metadata call adds, so an invalid name
/// fails as it does in Go rather than reading as missing.
#[cfg(windows)]
fn stat(path: &str) -> io::Result<()> {
    use std::os::windows::ffi::OsStrExt;
    use windows_sys::Win32::Foundation::{
        CloseHandle, ERROR_SHARING_VIOLATION, INVALID_HANDLE_VALUE,
    };
    use windows_sys::Win32::Storage::FileSystem::{
        CreateFileW, FILE_ATTRIBUTE_REPARSE_POINT, FILE_FLAG_BACKUP_SEMANTICS,
        GetFileAttributesExW, GetFileExInfoStandard, OPEN_EXISTING, WIN32_FILE_ATTRIBUTE_DATA,
    };
    // Go's fixLongPath leaves a path under 248 characters as it is.
    if path.len() >= 248 {
        return std::fs::metadata(path).map(|_| ());
    }
    let wide: Vec<u16> = std::ffi::OsStr::new(path)
        .encode_wide()
        .chain([0])
        .collect();
    let mut data: WIN32_FILE_ATTRIBUTE_DATA = unsafe { std::mem::zeroed() };
    // SAFETY: wide is NUL-terminated and data is the struct GetFileExInfoStandard fills.
    let ok = unsafe {
        GetFileAttributesExW(wide.as_ptr(), GetFileExInfoStandard, (&raw mut data).cast())
    };
    if ok != 0 && data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT == 0 {
        return Ok(());
    }
    if ok == 0 {
        let err = io::Error::last_os_error();
        if err.raw_os_error() == Some(ERROR_SHARING_VIOLATION as i32) {
            return std::fs::metadata(path).map(|_| ());
        }
    }
    // SAFETY: wide is NUL-terminated; the handle is closed below.
    let handle = unsafe {
        CreateFileW(
            wide.as_ptr(),
            0,
            0,
            std::ptr::null(),
            OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS,
            std::ptr::null_mut(),
        )
    };
    if handle == INVALID_HANDLE_VALUE {
        let err = io::Error::last_os_error();
        // Go's IsNotExist: a missing file or folder, or a network path that isn't there.
        return Err(match err.raw_os_error() {
            Some(2 | 3 | 53) => io::Error::new(io::ErrorKind::NotFound, err),
            _ => err,
        });
    }
    // SAFETY: a handle CreateFileW opened.
    unsafe { CloseHandle(handle) };
    Ok(())
}

#[cfg(not(windows))]
fn stat(path: &str) -> io::Result<()> {
    std::fs::metadata(path).map(|_| ())
}

/// Go's `path.Base`: the last element of a slash-separated path, trailing slashes dropped.
fn base(path: &str) -> &str {
    let trimmed = path.trim_end_matches('/');
    if trimmed.is_empty() {
        return if path.is_empty() { "." } else { "/" };
    }
    match trimmed.rfind('/') {
        Some(i) => &trimmed[i + 1..],
        None => trimmed,
    }
}

/// The operation Go's `os.Stat` names in its error.
#[cfg(windows)]
const STAT_OP: &str = "CreateFile";
#[cfg(not(windows))]
const STAT_OP: &str = "stat";

/// The system's reason for an error as Go words it: the message without Rust's
/// "(os error N)".
fn reason(err: &io::Error) -> String {
    let text = err.to_string();
    match err.raw_os_error() {
        Some(code) => text
            .strip_suffix(&format!(" (os error {code})"))
            .unwrap_or(&text)
            .to_string(),
        None => text,
    }
}

/// The image this process mapped. `std::env::current_exe` returns the path it was
/// launched by, so home-sync's `current` junction would hide the release, and resolving
/// that junction later would name whatever release it has moved on to.
#[cfg(windows)]
fn executable() -> Result<String, String> {
    use windows_sys::Win32::System::Threading::{GetCurrentProcess, QueryFullProcessImageNameW};
    // Go's windows.MAX_LONG_PATH.
    let mut buffer = vec![0u16; 32768];
    let mut n = buffer.len() as u32;
    // SAFETY: the buffer holds n UTF-16 units and outlives the call; the pseudo-handle
    // needs no closing.
    let ok =
        unsafe { QueryFullProcessImageNameW(GetCurrentProcess(), 0, buffer.as_mut_ptr(), &mut n) };
    if ok == 0 {
        return Err(reason(&io::Error::last_os_error()));
    }
    Ok(String::from_utf16_lossy(&buffer[..n as usize]))
}

#[cfg(not(windows))]
fn executable() -> Result<String, String> {
    let exe = std::env::current_exe().map_err(|e| reason(&e))?;
    let resolved: std::path::PathBuf = std::fs::canonicalize(&exe)
        .map_err(|e| format!("lstat {}: {}", exe.display(), reason(&e)))?;
    Ok(resolved.display().to_string())
}

/// Lays `lines` out as plain rows for a text area of this size, no row wider than `width`
/// and no more rows than `height`, as Go's `Panel` does. The last row says how to close it.
pub fn panel(lines: &[Line], width: usize, height: usize) -> Vec<String> {
    let (width, height) = (width.max(1), height.max(1));
    let column = lines
        .iter()
        .map(|l| uniseg::string_width(&l.label) + 2)
        .max()
        .unwrap_or(0);
    let mut rows = vec![split("Info", width).swap_remove(0), String::new()];
    for l in lines {
        let value = clean(&l.value);
        if width < column + 16 {
            rows.extend(split(&format!("{}: {}", l.label, value), width));
            continue;
        }
        let mut label = format!(
            "{}{}",
            l.label,
            " ".repeat(column - uniseg::string_width(&l.label))
        );
        for part in split(&value, width - column) {
            rows.push(format!("{label}{part}"));
            label = " ".repeat(column);
        }
    }
    rows.push(String::new());
    let mut closing = "Any key closes this";
    if rows.len() + 1 > height {
        rows.truncate(height - 1);
        closing = "Enlarge to read it all. Any key closes this";
    }
    rows.push(split(closing, width).swap_remove(0));
    rows
}

/// Keeps an error's text from moving the cursor or breaking a row.
fn clean(s: &str) -> String {
    s.chars()
        .map(|c| if c.is_control() { ' ' } else { c })
        .collect()
}

/// `s` in rows no wider than `width`, broken between grapheme clusters, a cluster wider than
/// a row written as `?`.
fn split(s: &str, width: usize) -> Vec<String> {
    let mut rows = Vec::new();
    let mut row = String::new();
    let mut used = 0;
    let (mut rest, mut state) = (s, -1);
    while !rest.is_empty() {
        let (cluster, after, w, next) = uniseg::first_grapheme_cluster_in_string(rest, state);
        (rest, state) = (after, next);
        if used > 0 && used + w > width {
            rows.push(std::mem::take(&mut row));
            used = 0;
        }
        if w > width {
            row.push('?');
            used += 1;
            continue;
        }
        row.push_str(cluster);
        used += w;
    }
    rows.push(row);
    rows
}
