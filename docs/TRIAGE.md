# Definition of done and failure triage

Two things go wrong in a project like this: work is called done before it can be
proved, and a red build is worked around instead of understood. This document
covers both.

## Definition of done

A ticket is done when all six hold. Items 1–4 are mechanical and are what
`scripts/presubmit.sh` checks; items 5–6 need a reader.

| # | Criterion | Checked by |
|---|---|---|
| 1 | The code builds from a clean configure | `presubmit.sh` (configure, build) |
| 2 | Every test passes, including the ones the change touched | `presubmit.sh` (tests) |
| 3 | Formatting and documentation links are clean | `presubmit.sh` (format, docs links) |
| 4 | The change is reproducible: no clock, no `random_device`, no network at test time | Review; the fixture policy in `docs/TESTING.md` |
| 5 | A test failed before the implementation and its output is recorded in the ticket | Review of the ticket's evidence section |
| 6 | The documentation that describes the behaviour was changed in the same commit | Review of the diff |

The presubmit script is a convenience, not the definition. Passing it while
skipping items 5 and 6 means the ticket is not done; it means the code compiles.

## When a check fails

Work through the table in order. The first rule is that a red result is
information: it means the pipeline did its job.

| Symptom | First thing to check | Do not |
|---|---|---|
| Configure fails | The error names the missing target or package; read the first error, not the last | Disable the feature to get past it |
| Build fails | Re-run the single failing command from `presubmit.sh` output | Add `-w` or remove `-Werror` |
| One test fails | Run that test alone with `--gtest_filter`; is it newly written or newly broken? | Skip or disable it |
| All tests fail | Environment: a missing tool, a stale build directory | Delete the build directory first without reading the error |
| Format check fails | Run `clang-format -i` on the listed files | Hand-edit the formatting |
| Docs link check fails | The target moved; update the link or the file | Delete the link |
| CI fails but local passes | Tool version or preset difference; reproduce with the same preset | Push again hoping for a different result |

## Triaging a failing test

1. **Reproduce it alone.** `ctest --test-dir build -R '<name>' --output-on-failure`,
   or the gtest binary with `--gtest_filter`.
2. **Read the assertion, not the summary.** gtest prints the expected and actual
   values at the failing line; the summary only repeats the name.
3. **Classify it:**
   - *New test, new code* - the code is wrong; fix the code.
   - *New test, old code* - the test encodes a new rule; the ticket is not done
     until the old code obeys it.
   - *Old test, new code* - decide which is right. If the rule changed, change
     the test in the same commit and say why in the message.
   - *Flaky* - non-determinism is a bug. Find the source (time, iteration order,
     unseeded generator) rather than re-running until green.
4. **Record the failure in the ticket** before fixing it. A fix with no recorded
   failure cannot be distinguished from a change that was never needed.

## Escalation

A check that cannot be made green in one working session is a scope gate, not a
test to skip: record it in `docs/SCOPE_GATES.md` under cut decisions, with the
consequence, and continue with the MUST tier. The one unacceptable outcome is
merging with a known failure.
