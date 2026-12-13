# Compare registrable domains in C and Rust

This standalone experiment compares libpsl's `psl_registrable_domain` with a
Rust lookup function in [src/lib.rs](src/lib.rs). The function borrows its
result from a lowercased UTF-8 input and uses the `publicsuffix` crate with
the same rule file as the C build. It handles absent inputs and rejects
leading dots before lookup. The libpsl ABI and build system are unchanged.

## Run from the repository root

Use Python 3.9 or later, stable Rust with Cargo, Meson, Ninja and a C
compiler. Initialize the pinned list submodule before configuring Meson.

```sh
git submodule update --init list
meson setup build
meson test -C build
cargo test --locked --manifest-path contrib/psl-compare/Cargo.toml
python3 contrib/psl-compare/compare.py --rules build/src/libpsl.so
```

On macOS use `build/src/libpsl.dylib`. Pass a trusted build from this checkout.
The script loads that shared library into Python and checks its built-in list
checksum against the submodule. Cargo uses the lockfile in this directory.
Lookups run offline after dependency setup.

## Reading the results

The script reads every active case in `list/tests/test_psl.txt`, lowercases
the inputs for both implementations and checks the results against the
official expectations. It maps the null input to Rust's `None` and stops on
unrecognized fixture syntax.

With `--rules`, the script also tests each rule and one name immediately
below it, replacing wildcards with a literal label and stripping exception
markers. It deduplicates names and uses C as the reference for these cases.
Agreement on generated cases cannot establish independent correctness.

Add `--raw` to compare the two unadapted Rust crates instead. This mode skips
the null input for Rust because both raw APIs require a byte slice. Expect
a nonzero exit if either crate differs. For example, the raw lookups may
return `example.com` for `.example.com`, which libpsl rejects. The `psl` crate
embeds its own list, so differences can reflect rule revisions.

The script exits nonzero on any mismatch in the selected mode. This checks
only registrable-domain lookup. Cookie handling, Unicode normalization,
general input validation, C bindings, performance and list updates are
outside the experiment.
