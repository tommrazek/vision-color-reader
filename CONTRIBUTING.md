# Contributing

Use the public issue tracker for reproducible bugs and design discussions. Search existing issues first. If you have a fix, open a focused pull request against `public` and link the issue. Maintainers review changes before merging.

- Include the source commit, host OS, relevant tool versions, board profile and firmware. Describe the last successful step, the unexpected behavior and a safe way to reproduce it. No hardware run is required for a report.
- Keep books, device serials, account details, mount paths, executable packages, firmware and raw journals out of reports and attachments. Use minimal synthetic examples. Report security-sensitive issues privately to the maintainer.
- Keep upstream packages external. For a dependency change include the upstream source, exact revision, checksum and license review. Update the source allowlist when adding a file.
- Explain changes to hardware checks, storage ownership, startup selection and recovery. Do not remove a guard simply to make another model pass.
- List checks actually performed, results and remaining gaps. Never risk a device just to submit a change.

The offline checks in `tests/` cover sparse preparation, screen generation, USB state transitions with a stub host, FAT diagnostic handling and missing books at startup. They need a C compiler, zstd, Python 3.11 or later and LuaJIT. They do not validate installation.

```sh
python3 -B -m unittest discover -s tests
luajit tests/test_resume.lua
```
