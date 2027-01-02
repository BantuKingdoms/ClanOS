# English-only conversion — DRAFT, UNVERIFIED

Status: tooling only. The conversion has NOT been applied to the codebase in this PR.
`english_all.py` is fail-closed: `audit` refuses to proceed on any duplicate or real
name clash; `apply` aborts unless the audit is clean; `gate` fails while any Polish remains.

Run order (CI does this): audit -> apply -> gate -> make testy-host -> QEMU suite.

Breaking change when applied: on-disk keys are renamed (c1_lang, C1-DATA, C1-VAULT).
Existing installs/vaults will not be readable. Fresh installs only.

Do not merge until the audit is clean and the full test suite passes on CI.
