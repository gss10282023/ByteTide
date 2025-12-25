# Protocol

ByteTide's network protocol has two layers:

1) **Frame layer (framing)**: solves TCP packet splitting/coalescing and provides a versioned, extensible envelope.  
2) **Message layer**: defines the payload schemas (handshake, chunk requests/responses, etc.).

## Frame Header

All multi-byte integers use **network byte order (big-endian)**.

```
0               4               8              12             16
+---------------+---------------+---------------+---------------+
|   magic(u32)  | version(u16)  |  msg(u16)     |  len(u32)     |
+---------------+---------------+---------------+---------------+
|  error(u16)   |  reserved(u16)|      payload (len bytes)      |
+---------------+---------------+---------------+---------------+
```

- `magic`: fixed to `BTID` (0x42544944)
- `version`: currently `1`
- `msg`: message type (u16)
- `len`: payload length in bytes (u32)
- `error`: error code (u16, `0` means OK)

## Handshake

The handshake state machine is intentionally small (≤ 6 states):

```mermaid
sequenceDiagram
  participant C as Client (btidectl)
  participant S as Server (btided)
  C->>S: TCP connect
  S-->>C: Frame{msg=ACP}
  C-->>S: Frame{msg=ACK}
  C-->>S: Frame{msg=HAVE,len=0}
  S-->>C: Frame{msg=HAVE,bitfield}
```

```mermaid
stateDiagram-v2
  [*] --> TCP_CONNECTED
  TCP_CONNECTED --> WAIT_ACP
  WAIT_ACP --> ESTABLISHED: recv ACP / send ACK
  ESTABLISHED --> [*]: close
```

The implementation prints handshake state-transition logs with the `HS` keyword (e.g. `[btided] HS ...` / `[btidectl] HS ...`).

After the connection reaches `ESTABLISHED`, the client can send a `HAVE` request to fetch the peer's chunk-availability bitfield (used for rarest-first/endgame scheduling).

## Message Types（v1）

| msg | Name | Direction | Description |
|---:|---|---|---|
| 0x0002 | `ACP` | S→C | accept/hello |
| 0x000c | `ACK` | C→S | ack |
| 0x00ff | `PNG` | any | ping |
| 0x0000 | `POG` | any | pong |
| 0x0004 | `HAVE` | C↔S | request/return the chunk availability bitfield |
| 0x0006 | `REQ` | C→S | request a chunk |
| 0x0007 | `RES` | S→C | return a chunk |
| 0x0003 | `DSN` | any | disconnect |

## Payload conventions

To keep parsing simple, `REQ/RES` use a fixed layout for key fields (string fields are ASCII and may include a trailing `\\0`):

- `REQ` payload:
  - `offset(u32)`, `size(u32)`, `chunk_hash[64]`, `ident[1024]`
- `RES` payload:
  - always includes metadata: `offset(u32)`, `size(u32)`, `chunk_hash[64]`, `ident[1024]`
  - when `error==0`, append `data[size]`; when `error!=0`, omit `data` (so the client can associate errors with the chunk and retry).

### HAVE

- `HAVE` request: empty payload (`len==0`)
- `HAVE` response payload:
  - `ident[1024]` (right-padded with `\\0`)
  - `nchunks(u32)`
  - `bitfield[(nchunks+7)/8]`

The `bitfield` uses **LSB-first** encoding: chunk `i` maps to bit `i%8` of `bitfield[i/8]` (least-significant bit is bit0).

## Error codes (example)

| error | Meaning |
|---:|---|
| 0 | OK |
| 1 | Bad request |
| 2 | Not found |
| 3 | Internal error |
