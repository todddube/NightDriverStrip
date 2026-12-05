# Code style

The firmware's style rules come from Dave Plummer's original contributing guide, kept word for word in
[archive/CONTRIBUTING.md](archive/CONTRIBUTING.md). They still apply here:

- **Match what's around you.** Work in the style of the function, then the class, then the file. If those disagree, do
  whatever changes the least. The codebase mixes camelCase and Hungarian names; don't reformat it in passing.
- **Keep it simple.** Prefer the least that an experienced C++ programmer has to learn before being useful in the code. No
  variadic-template cleverness unless it clearly shrinks the source.
- **BlinkenPerBit.** Measure a change by how much blinking awesomeness it adds per byte of source and binary it costs.

This project's own conventions, on top of those:

- **Firmware:** keep changes small and focused, one concern per commit, and explain the why in the commit message. Prove
  dead-code removals with `tools/macro_snapshot.py` or a symbol comparison. Build with `pio run -e mesmerizer` (`make
  build`). Threading and persistence rules are in [CLAUDE.md](../CLAUDE.md).
- **Web UI:** call the board only through `site/src/api/device.js`, style with the CSS variables in `styles.css`, use the
  shared `Modal` for dialogs, and keep `npm run lint` at zero warnings (`react-hooks/exhaustive-deps` is an error).
- **Before committing:** `make check` (dependency guard, lint, tests, firmware build). CI runs the same on every push.
