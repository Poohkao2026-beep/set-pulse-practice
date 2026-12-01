# What I wanted to learn before building SET-PULSE

This is a practice repo, not an early release of the flagship. I built it to
check that I understand the hard parts before I try to put them together for
real. The flagship will be a separate implementation. I'll carry the lessons
and test ideas forward, not this code.

## Run one small experiment

The [README](../README.md#run) shows how to make a journal of 1,000 synthetic
events with seed 42. Run replay twice on the same file. Does the count match?
Does inspect report zero corrupt or truncated bytes? Does replay print the same
digest? In the initial Linux verification, both replays returned
`10628449459779512318` for that journal. This is a reproducible smoke test, not
a speed result or proof of identical application state. Use a new filename:
the practice writer replaces its output file. The ingest demo writes directly
to disk; it does not wire the sequence tracker, ring, and market state into a
single pipeline. The replay demo reads and hashes; it does not run that
pipeline either.

## What the exercise did and did not answer

| Question | What works here | What I still need to prove |
| --- | --- | --- |
| How do I notice a gap? | A single sequence tracker labels the expected value, an immediate duplicate, older values, and forward gaps. | A real feed needs a declared sequence scope and reset rule. This tracker does not buffer future events or recover a gap. |
| What happens when a queue fills? | A bounded ring reports full or shutdown. A synthetic four-producer/four-consumer test compares aggregate totals. | The caller still chooses what to do. A push racing with shutdown may succeed; a stalled producer can delay delivery, and a throwing payload operation can leave a slot claimed. |
| What can I recover from a file? | The reader verifies CRC32C, skips a full record with a bad checksum, and reports incomplete tails. | Opening the writer truncates the old file. A stream flush is not durability. The reader loads the whole file, uses native-endian field reads, and does not fully validate the header. |
| Does replay match? | Ordered recovered fields and recovery counts feed a repeatable diagnostic digest. | A matching digest is not an event-by-event comparison. The 10,000-trade property check checks for a nonzero digest, not complete equivalence. |
| Is the market math reliable? | Small synthetic inputs exercise last price, volume, count, and integer VWAP. | The sums can wrap; rejected numerator terms still change the denominator. Valid inputs, overflow policy, and both accumulator updates need one explicit contract. |

Details: [sequencing and failure handling](architecture/failure-model.md),
[queue contract](architecture/concurrency.md),
[journal format](protocols/journal-format.md), and
[replay digest](architecture/replay-determinism.md).

## What I want the flagship to prove before measuring speed

1. **Gap recovery.** Start with a synthetic session: apply messages 100–101,
   then observe a heartbeat announcing 105. Buffer 104–105 without applying
   them; recover 102–103, then apply 102–105 exactly once. The final applied
   sequence should match an ordered baseline, including after overlap and
   duplicate delivery. This is a proposed test, not a claimed feature or a
   model of the exchange's transport.
2. **Restart correctness.** Compare uninterrupted replay to checkpoint and
   restart after a cancellation and an expiry. Late input must not bring
   either item back. Define what the checkpoint includes: at least the
   cursor, replay clock, and any relevant sequence watermarks. Make a
   live-state-only checkpoint fail the fixture as a control.
3. **Durability and bounds.** Decide what a successful append promises.
   Make an unreadable file distinct from an empty one. Test a bounded reader
   against a truncated final write, unsupported format, and a long journal.
4. **State equality and arithmetic.** Compare accepted events and state at
   each step to a straightforward reference implementation. Test signed
   inputs, zero quantity, overflow boundaries, and restart. Require each submitted queue ID to
   arrive exactly once, and test pauses, shutdown, and sanitizer builds. Only
   then benchmark comparable builds with the toolchain and workload recorded.

All inputs in this repository are synthetic. There are no real feed
credentials, live market connections, or claims of production readiness.
