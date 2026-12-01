# Architecture

```mermaid
flowchart LR
  G["Seeded synthetic generator"] --> E["Canonical TradeEvent"]
  E --> Q["Bounded MPMC ring"]
  E --> S["Sequence integrity"]
  E --> J["Append-only journal"]
  J --> R["Recovery scan"]
  R --> P["Replay digest"]
  E --> M["Market state"]
  Q --> P
```

The current applications generate synthetic trades, append them to a binary journal,
scan journal records, and calculate a deterministic digest. `MpmcRing` is a standalone
bounded queue; it is not wired into the CLI pipeline. The sequence engine and market
state are also standalone components. Metrics, real feed adapters and network transport
are not implemented.
