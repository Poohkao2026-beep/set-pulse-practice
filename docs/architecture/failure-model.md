# Failure handling

`MpmcRing::try_push` reports `Pushed`, `Full` or `ShutDown`; `try_pop` returns an empty
optional when no published item is available. The caller must choose a backpressure
policy. The ring does not drop an event to make room. A push racing with `shutdown()` may
still complete if it observed the open state before shutdown; consumers may drain items
already published. Concurrent destruction is not supported.

Journal append reports stream write status. `flush()` transfers buffered stream data but
does not promise durable storage. Recovery reports checksum failures and truncated bytes.
Corrupt records are skipped without repair. Every frame is 52 bytes, so a frame with a
damaged size field or CRC is counted and skipped and the next frame is read; only fewer
than 52 bytes at the end count as a torn tail, and `truncated_bytes` counts all of them. File-open failures currently return an empty recovery result, so callers
cannot distinguish a missing file from an empty journal.

The CLI has minimal argument handling and does not report every close/flush failure.
Disk saturation policy, rotation, durable commit points, disconnect recovery and metrics
remain unimplemented.
