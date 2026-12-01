# Replay determinism

The current replay tool reads journal records in file order and hashes the canonical
44-byte payload of each recovered trade. The digest is 64-bit FNV-1a, initialized to
`14695981039346656037`; for each byte it XORs the byte and multiplies by
`1099511628211`, with unsigned wraparound. It then XORs and multiplies once for the
corrupted-record count and once for the truncated-byte count.

Identical recovered trades and recovery counts produce the same digest. The digest is not
cryptographic and does not include application configuration or source-code version.
The current reader reconstructs fields using host-native `memcpy`; cross-endian replay
has not been verified. Timed replay, injectable clocks and state snapshots are not
implemented.
