# Concurrency

`MpmcRing<T, Capacity>` is bounded and requires `Capacity` to be a power of two greater
than one. Each slot has a sequence counter and storage for a live `T`. Producers claim
positions with relaxed compare/exchange, acquire-load the slot sequence, construct the
value, then release-store the published sequence. Consumers acquire-load the sequence,
claim the dequeue position, move and destroy the value, then release-store the slot's
next reusable sequence.

The enqueue and dequeue counters and shutdown flag are separately aligned to 64 bytes.
`try_push` returns `Pushed`, `Full` or `ShutDown`; `try_emplace` constructs in the slot.
`try_pop` returns `std::nullopt` when no published item is available. `empty()`, `full()`
and `size()` are concurrent snapshots, not synchronization operations.

Shutdown prevents pushes that observe the flag. A producer racing with shutdown can
still publish an item. Already-published items remain available to consumers. The
destructor destroys remaining published values and must not run concurrently with any
operation. The queue is non-copyable and has no separate blocking wait or retry policy.
