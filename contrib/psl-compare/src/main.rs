use psl_compare::registrable_domain;
use publicsuffix::{List, Psl};
use std::io::{self, BufRead};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut args = std::env::args_os().skip(1);
    let data = std::fs::read(args.next().ok_or("missing PSL path")?)?;
    let list = List::from_bytes(&data)?;
    let raw = args.next().is_some_and(|arg| arg == "--raw");
    for line in io::stdin().lock().lines() {
        let line = line?;
        // An absent input is a blank line. Prefix real strings to preserve empty names.
        let name = if line.is_empty() {
            None
        } else {
            Some(line.strip_prefix('+').ok_or("invalid input record")?)
        };
        if raw {
            let bytes = name.ok_or("raw mode requires a name")?.as_bytes();
            let dynamic = list.domain(bytes).map(|d| d.as_bytes()).unwrap_or_default();
            let embedded = psl::domain(bytes).map(|d| d.as_bytes()).unwrap_or_default();
            println!(
                "{}\t{}",
                std::str::from_utf8(dynamic)?,
                std::str::from_utf8(embedded)?
            );
        } else {
            println!("{}", registrable_domain(&list, name).unwrap_or_default());
        }
    }
    Ok(())
}
