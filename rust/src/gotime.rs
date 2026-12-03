//! Go's `time.Parse(time.RFC3339, value)`, for the build-time stamp the Go builds carried:
//! the same values accepted, as the same instant, and the same error text for the rest.

const LAYOUT: &str = "2006-01-02T15:04:05Z07:00";

/// The instant `value` names, as Unix seconds and nanoseconds, or Go's error for it.
pub(crate) fn parse_rfc3339(value: &str) -> Result<(i64, i32), String> {
    let cannot = |value_elem: &str, layout_elem: &str| {
        format!(
            "parsing time {} as {}: cannot parse {} as {}",
            quote(value),
            quote(LAYOUT),
            quote(value_elem),
            quote(layout_elem)
        )
    };
    let out_of_range = |what: &str| format!("parsing time {}: {what} out of range", quote(value));

    let mut rest = value.as_bytes();
    // 2006
    if rest.len() < 4 || !rest[0].is_ascii_digit() {
        return Err(cannot(text(rest), "2006"));
    }
    if !rest[..4].iter().all(u8::is_ascii_digit) {
        return Err(cannot(text(rest), "2006"));
    }
    let year = number(&rest[..4]);
    rest = &rest[4..];
    rest = literal(rest, b'-').ok_or_else(|| cannot(text(rest), "-"))?;
    // 01
    let hold = rest;
    let (month, after) = getnum(rest, true).ok_or_else(|| cannot(text(hold), "01"))?;
    if !(1..=12).contains(&month) {
        return Err(out_of_range("month"));
    }
    rest = literal(after, b'-').ok_or_else(|| cannot(text(after), "-"))?;
    // 02: any one or two digits; the date is checked once it's all read.
    let hold = rest;
    let (day, after) = getnum(rest, true).ok_or_else(|| cannot(text(hold), "02"))?;
    rest = literal(after, b'T').ok_or_else(|| cannot(text(after), "T"))?;
    // 15: one digit or two.
    let hold = rest;
    let (hour, after) = getnum(rest, false).ok_or_else(|| cannot(text(hold), "15"))?;
    if !(0..24).contains(&hour) {
        return Err(out_of_range("hour"));
    }
    rest = literal(after, b':').ok_or_else(|| cannot(text(after), ":"))?;
    // 04
    let hold = rest;
    let (minute, after) = getnum(rest, true).ok_or_else(|| cannot(text(hold), "04"))?;
    if !(0..60).contains(&minute) {
        return Err(out_of_range("minute"));
    }
    rest = literal(after, b':').ok_or_else(|| cannot(text(after), ":"))?;
    // 05, and a fractional second the layout doesn't name, after a period or a comma.
    let hold = rest;
    let (second, after) = getnum(rest, true).ok_or_else(|| cannot(text(hold), "05"))?;
    if !(0..60).contains(&second) {
        return Err(out_of_range("second"));
    }
    rest = after;
    let mut nanos = 0;
    if rest.len() >= 2 && (rest[0] == b'.' || rest[0] == b',') && rest[1].is_ascii_digit() {
        let mut n = 2;
        while n < rest.len() && rest[n].is_ascii_digit() {
            n += 1;
        }
        // Go reads at most nine digits; the rest are dropped.
        let digits = &rest[1..n.min(10)];
        nanos = number(digits) as i32;
        for _ in digits.len()..9 {
            nanos *= 10;
        }
        rest = &rest[n..];
    }
    // Z07:00
    let hold = rest;
    let offset = if rest.first() == Some(&b'Z') {
        rest = &rest[1..];
        0
    } else {
        let bad = || cannot(text(hold), "Z07:00");
        if rest.len() < 6 || rest[3] != b':' {
            return Err(bad());
        }
        let (sign, hh, mm) = (rest[0], &rest[1..3], &rest[4..6]);
        rest = &rest[6..];
        let (hours, _) = getnum(hh, true).ok_or_else(bad)?;
        let (minutes, _) = getnum(mm, true).ok_or_else(bad)?;
        if hours > 24 {
            return Err(out_of_range("time zone offset hour"));
        }
        if minutes > 60 {
            return Err(out_of_range("time zone offset minute"));
        }
        let offset = (hours * 60 + minutes) * 60;
        match sign {
            b'+' => offset,
            b'-' => -offset,
            _ => return Err(bad()),
        }
    };
    if !rest.is_empty() {
        return Err(format!(
            "parsing time {}: extra text: {}",
            quote(value),
            quote(text(rest))
        ));
    }
    if day < 1 || day > days_in(month, year) {
        return Err(out_of_range("day"));
    }
    let days = days_from_civil(year, month, day);
    let seconds = days * 86_400 + hour * 3600 + minute * 60 + second - offset;
    Ok((seconds, nanos))
}

/// The rest of the value, which only ever splits after an ASCII byte.
fn text(rest: &[u8]) -> &str {
    std::str::from_utf8(rest).unwrap_or_default()
}

fn literal(rest: &[u8], c: u8) -> Option<&[u8]> {
    match rest.first() {
        Some(&b) if b == c => Some(&rest[1..]),
        _ => None,
    }
}

fn number(digits: &[u8]) -> i64 {
    digits.iter().fold(0, |n, d| n * 10 + i64::from(d - b'0'))
}

/// Go's getnum: one or two leading digits, or exactly two when `fixed`.
fn getnum(s: &[u8], fixed: bool) -> Option<(i64, &[u8])> {
    let digit = |i: usize| s.get(i).is_some_and(u8::is_ascii_digit);
    if !digit(0) {
        return None;
    }
    if !digit(1) {
        if fixed {
            return None;
        }
        return Some((i64::from(s[0] - b'0'), &s[1..]));
    }
    Some((
        i64::from(s[0] - b'0') * 10 + i64::from(s[1] - b'0'),
        &s[2..],
    ))
}

fn days_in(month: i64, year: i64) -> i64 {
    match month {
        2 if year % 4 == 0 && (year % 100 != 0 || year % 400 == 0) => 29,
        2 => 28,
        4 | 6 | 9 | 11 => 30,
        _ => 31,
    }
}

/// Days from 1970-01-01 to the proleptic Gregorian date (Howard Hinnant's algorithm).
fn days_from_civil(year: i64, month: i64, day: i64) -> i64 {
    let y = if month <= 2 { year - 1 } else { year };
    let era = y.div_euclid(400);
    let yoe = y - era * 400;
    let mp = (month + 9) % 12;
    let doy = (153 * mp + 2) / 5 + day - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146_097 + doe - 719_468
}

/// Go's time-package quote: printable ASCII as it is with `"` and `\` escaped, every
/// other byte as `\xNN`.
fn quote(s: &str) -> String {
    let mut out = String::from("\"");
    for c in s.chars() {
        if !(' '..'\u{80}').contains(&c) {
            let mut buf = [0u8; 4];
            for b in c.encode_utf8(&mut buf).bytes() {
                out.push_str(&format!("\\x{b:02x}"));
            }
        } else {
            if c == '"' || c == '\\' {
                out.push('\\');
            }
            out.push(c);
        }
    }
    out.push('"');
    out
}
