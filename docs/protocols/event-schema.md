# Event schema

The current serialized event is `TradeEvent`, encoded as exactly 44 bytes in this order:

| Offset | Width | Field | Encoding |
|---:|---:|---|---|
| 0 | 8 | Wall-clock timestamp, nanoseconds | Unsigned 64-bit little-endian |
| 8 | 8 | Monotonic timestamp, nanoseconds | Unsigned 64-bit little-endian |
| 16 | 8 | Source sequence | Unsigned 64-bit little-endian |
| 24 | 4 | Instrument ID | Unsigned 32-bit little-endian |
| 28 | 8 | Price in integer ticks | Signed 64-bit little-endian two's-complement representation |
| 36 | 8 | Quantity | Unsigned 64-bit little-endian |

`EventKind` reserves numeric values 1 through 7 for Trade, QuoteUpdate,
InstrumentDefinition, SessionStatus, Heartbeat, SequenceReset and SnapshotBoundary.
Those additional kinds do not yet have serialized payloads. The journal header carries
format version 1; there is no per-event schema version.

All values produced by this project are synthetic. This is not an exchange protocol.
