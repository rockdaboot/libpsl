//! Standalone registrable-domain lookup for the libpsl comparison.

use publicsuffix::{List, Psl};

/// Like libpsl, expect a lowercased domain. The result borrows its input.
/// This only handles lookup. Input conversion and cookie policy are separate.
pub fn registrable_domain<'a>(list: &List, name: Option<&'a str>) -> Option<&'a str> {
    let name = name?;
    if name.starts_with('.') || name.is_empty() {
        return None;
    }
    let domain = list.domain(name.as_bytes())?;
    std::str::from_utf8(domain.as_bytes()).ok()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn list() -> List {
        List::from_bytes(
            b"// ===BEGIN ICANN DOMAINS===\ncom\nuk\nco.uk\n*.ck\n!www.ck\n// ===END ICANN DOMAINS===\n",
        ).unwrap()
    }

    #[test]
    fn rejects_missing_empty_and_leading_dot() {
        let rules = list();
        for name in [
            None,
            Some(""),
            Some(".example.com"),
            Some(".example.example"),
        ] {
            assert_eq!(registrable_domain(&rules, name), None);
        }
    }

    #[test]
    fn returns_only_the_registrable_part() {
        let rules = list();
        for (name, expected) in [
            ("co.uk", None),
            ("a.example.co.uk", Some("example.co.uk")),
            ("a.b.example.com.", Some("example.com.")),
            ("test.ck", None),
            ("a.test.ck", Some("a.test.ck")),
            ("a.www.ck", Some("www.ck")),
            ("a.b.unknown", Some("b.unknown")),
        ] {
            assert_eq!(registrable_domain(&rules, Some(name)), expected, "{name}");
        }
    }
}
