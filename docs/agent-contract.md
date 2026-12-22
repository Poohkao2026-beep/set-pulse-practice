# Working with coding agents

Poohkao owns SET-PULSE's C++20 core: the ring, the journal format and the
replay that must give the same answer every time. A coding agent is a fast
contractor that works inside a locked contract. It may write tests, fixtures,
tools, CI and docs against the boundaries below, and nothing it writes may
weaken them.

Every rule here is either checked by code that runs in CI, or marked
**planned** with what is missing.

## Frozen invariants

| Invariant | Where it lives | What fails if it breaks |
|---|---|---|
| Replay is deterministic: the same journal gives the same digest, every time | `src/replay.cpp`, [replay determinism](architecture/replay-determinism.md) | The `replay` check: seed 42 x 100,000 trades must write a journal with the pinned SHA-256 and replay to the pinned digest twice in a row. |
| The journal format is fixed: 16-byte header, 52-byte frames, CRC32C over each record | `src/journal.cpp`, [journal format](protocols/journal-format.md) | The pinned SHA-256 above, and the `fixtures` check: eight fixed journals must give exact exit codes, counts and digests worked out by a Python model, not by replay. |
| A damaged record costs only that record, and is reported | `recover_journal` in `src/journal.cpp` | The `corruption`, `chaos` and `fixtures` checks. A bad record makes replay exit 3; a torn tail keeps every complete record; a journal that cannot be opened exits 2. |
| No data race, memory error or undefined behaviour on any path the tests reach | everything | The `tsan` and `asan-ubsan` checks, with GCC and Clang. |
| Warnings are errors, and the code is formatted and lint-clean | `CMakeLists.txt`, `.clang-format` | `-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror` in every build; the `lint` check runs clang-format and clang-tidy (bugprone and clang-analyzer) with warnings as errors. |
| Every event is synthetic | `include/setpulse/synthetic.hpp` | Review. No check can tell real market data from synthetic, so this one rests on the diff. |

**Not covered:** whole records that are missing or out of order, and a full disk during ingest,
can pass without a warning. See [known issues](known-issues.md#records-that-can-be-lost-without-a-warning).

**Planned:** no test proves the ring makes no heap allocation after start-up,
no mutation check proves each memory order in `include/setpulse/core/` is
needed, and no CI job runs replay on a big-endian or ARM target. PeakPulse has
all three kinds of check; bringing them here is on the list.

## What an agent may and may not edit

| Path | Agent |
|---|---|
| `include/setpulse/`, `src/`, `apps/` | Only when Poohkao asks for that change. A change to the journal or replay output must update [journal format](protocols/journal-format.md) and the golden values in `tools/verify.py`, and say why in the commit. |
| `tests/fixtures/journal/` | Only by running `python3 tools/journal_fixtures.py make build/release/setpulse-ingest`, whose answers come from the Python model. Never edited by hand. |
| `tests/`, `tools/`, `.github/workflows/` | Yes. |
| `docs/`, `README.md`, `CHANGELOG.md` | Yes. |

Commit subjects start with `Builder:` for code and `Verifier:` for checks, so
the code and the checks that judge it do not move in one commit. **Planned:**
PeakPulse checks this in CI with `tools/role_check.py`; here it is a
convention only.

## Do not

- Do not change a pinned SHA-256, digest, exit code or fixture answer to get a
  pass. If the encoding changed on purpose, say so in the commit.
- Do not change a memory order, an `alignas` or a public signature without
  Poohkao's ask.
- Do not add real market data, or claim exchange, protocol or durability
  behaviour the code does not have. [Known issues](known-issues.md) lists the
  gaps; `ofstream::flush` is not `fsync`.
- Do not skip, disable or quarantine a test.
- Do not rewrite history, force-push, merge or close a pull request.

## Verification gates

CI runs these on every pull request.

```sh
python3 tools/verify.py doctor
python3 tools/verify.py run --all      # release, asan-ubsan, tsan, replay, corruption, chaos, fixtures, lint
python3 -m unittest discover -s tools -p 'test_*.py'
```

The `fixtures` check runs `tools/journal_fixtures.py check` against the built replay. `build/verify/report.json` must say `"ok": true`. `verify.py list` says what
each check proves and what it does not. See [verification](verification.md).

A green run is necessary, not sufficient. Review an agent's diff for scope
creep near the ring or the journal, wider visibility, or a shortcut around an
error path.

## Prompt template

One deliverable per prompt, with the boundaries spelled out.

> **Task:** [one deliverable]
> **Files allowed to edit:** [exact paths]
> **Read-only reference files:** [the headers and tests that define the contract]
> **Invariants (must hold):** [two to four from the table above]
> **Do NOT:** [the forbidden changes]
> **Verification:** [the exact commands the result must pass]

A filled-in example:

> **Task:** Add deterministic fixture tests for sequence gaps and duplicates.
> **Files allowed to edit:** `tests/unit/sequence_test.cpp`
> **Read-only reference files:** `include/setpulse/sequence.hpp`,
> `tests/unit/journal_test.cpp`
> **Invariants (must hold):** deterministic replay output; the journal format
> and exit codes stay as they are.
> **Do NOT:** edit anything under `include/` or `src/`; change a pinned value.
> **Verification:** `python3 tools/verify.py run --all` reports `"ok": true`.
