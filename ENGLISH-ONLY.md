# English-only conversion: draft

The conversion is not applied by this PR. The gate scans third-party files too;
third-party and license files must be reviewed rather than silently excluded.
The current word-based gate is a screening tool, not proof that all content is
English. Images, unsupported formats and translation accuracy require review.

The audit blocks ambiguous names, destination clashes and identifier merges.
Reports are written outside the repository. Set `ENGLISH_REPORT_DIR` to choose
that location. The converter preserves its own source and does not automatically
rewrite vendor or license files. Those files remain subject to the gate.

Do not merge until outstanding findings are resolved, conversions reviewed,
host tests and QEMU tests pass, and storage compatibility is addressed. Applying
renames changes persistent keys, so existing installs and vaults require a
migration plan. This workflow does not yet run QEMU tests.
