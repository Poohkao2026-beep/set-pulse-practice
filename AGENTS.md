# AGENTS.md

Offline C++20 practice project: synthetic trades, CRC32C journal, deterministic replay.

- Before you call a change done, run `python3 tools/verify.py run --all` and read `build/verify/report.json`. It must say `"ok": true`.
- If `replay` fails on the journal SHA-256, the encoding changed. Update the golden values only when that change is intended, and say why in the commit.
- Keep every event synthetic. Do not claim exchange, protocol or durability behaviour the code does not have; `docs/known-issues.md` lists the gaps.
- The full contract, with the invariants, the files you may edit, the gates and a prompt template, is in `docs/agent-contract.md`.
