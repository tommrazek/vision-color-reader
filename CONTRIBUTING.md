# Contributing

Pull requests are welcome. Target `public` and link the relevant issue. Search existing reports before opening a new one. For a substantial change to startup, USB, recovery or a dependency, discuss the design in an issue before submitting code.

## Reporting a problem

Include the commit or build, host OS, reader model, firmware, steps, expected result and what happened. For USB issues, mention whether you ejected before unplugging. No new hardware run is required for a bug report. Stop if reproducing the issue would risk data or hardware. Report security-sensitive issues privately to the maintainer.

## Preparing a pull request

1. Keep the diff focused on one change. Describe the user-visible effect, how the change works and any new failure modes. Include a regression test for a bug fix where possible.
2. Keep the measured device checks intact. Explain any effect on startup selection, partition writes, USB ownership, shutdown, recovery and existing settings. Describe a safe route back to stock if the change affects boot.
3. Keep upstream packages external. For dependency changes, provide the source URL, exact version or revision, checksum and license review. Update the source allowlist when adding files.
4. Use synthetic books and redacted excerpts. Exclude firmware, packages, generated images, books, keys, device identifiers, account data, private paths and raw journals from commits and attachments.
5. Run the relevant offline checks and record their results, including skips. Attach evidence from your physical reader as described below. Keep the evidence current when you change the submitted code.

## Evidence required from contributors

Every pull request must include **evidence of a test on the contributor’s physical reader**. Give the tested commit, reader model and board, stock firmware revision, host OS, steps, expected behavior, observed result and remaining gaps. Include a short redacted log excerpt, a cropped photograph or a reproducible written test record with concrete observations.

For example, a USB fix should identify the synthetic file type, whether it was open, how it was removed, the eject and disconnect sequence, the screen after return and the result of a normal restart. For a documentation change, walk through the affected instructions on the reader and report what you could verify safely. Never trigger a reset, interrupt a write or take a risk solely to satisfy this requirement. If you cannot test safely, share your findings in an issue first.

## Local checks

Use a C compiler, zstd, Python 3.11 or later with LZMA, and LuaJIT. Put Zig 0.14.1 on PATH to exercise the ARM selector test. Report a skipped compiler test explicitly.

```sh
python3 -B -m unittest discover -s tests -v
luajit tests/test_resume.lua
git diff --check
```

These tests cover sparse preparation, archive handling, selector sizing, screen generation, simulated USB transitions, FAT diagnostics and missing resume targets. They cannot establish that a physical installation is safe.

## Maintainer acceptance

Maintainers review the diff and hardware evidence, then test the proposed revision in the emulator before merging. The acceptance run covers startup, USB sharing, removal of an open book, storage checks and a cold restart. Changes to startup also need a verified return to stock. The maintainer records the revision, result and any limits of emulation. A failed check blocks acceptance pending investigation. Contributors do not need the private emulator.
