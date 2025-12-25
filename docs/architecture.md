# Architecture

ByteTide ships three user-facing binaries:

- `pkgmake`: generates `.bpkg` metadata (ident/size/Merkle root/chunk hashes) from an input file.
- `btided`: distribution daemon (listens on a port, manages connections, serves chunk requests).
- `btidectl`: download client (requests chunks, writes to disk, verifies, resumes, and verifies the final root hash).

## Modules (logical)

- `net/`: framing protocol, codec, and per-connection I/O buffers (handles partial/coalesced packets).
- `scheduler/`: chunk selection and concurrency strategy (pipeline, rarest-first, endgame).
- `storage/`: disk writes, preallocation, and progress bitset persistence (`state.bin`).
- `bpkg/`: `.bpkg` parsing and Merkle verification (reuses the existing parser and SHA256 implementation).

## Threading model (current)

- `btided`: a single event-loop (epoll) thread handles accept/read/write. Each connection has an `rx` decoder and a `tx` send queue, with a write-buffer cap (default 4MiB) to prevent unbounded growth.
- `btidectl`: a single-process `poll()`-driven multi-connection event loop. It can connect to multiple seeds, computes per-chunk peer availability from `HAVE` bitfields, and schedules accordingly.
- CPU-intensive work:
  - chunk-level SHA256 verification runs after receiving data (fast fail/retry)
  - final Merkle Root verification can be `single` (single-thread) or `pool` (thread-pool parallel)

## Data flow (end-to-end)

```mermaid
sequenceDiagram
  participant C as btidectl
  participant S as btided
  participant D as Disk
  C->>S: CONNECT (TCP)
  S-->>C: ACP
  C-->>S: ACK
  loop chunks
    C->>S: REQ(ident, chunk_hash, offset, size)
    S-->>C: RES(ident, chunk_hash, offset, size, data)
    C->>D: write(offset, data)
    C->>C: sha256(data)==chunk_hash ?
    C->>D: update(state.bin)
  end
  C->>C: Merkle Root verify
```

## Scheduling (btidectl)

```mermaid
flowchart TD
  A[Collect peers' HAVE bitfields] --> B[Compute per-chunk availability count]
  B --> C{strategy?}
  C -->|sequential| D[In chunk-index order]
  C -->|rarest| E[By ascending availability]
  D --> F[Maintain global in-flight<=concurrency]
  E --> F
  F --> G{endgame?}
  G -->|no| H[Request each chunk from 1 peer]
  G -->|yes| I[Allow duplicate requests for tail chunks]
  H --> J[Write to disk + sha256 + persist state.bin]
  I --> J
```

## Running

Recommended via Docker:

```bash
./scripts/demo.sh
```

Multi-peer rarest-first demo:

```bash
./scripts/demo_rarest.sh
```
