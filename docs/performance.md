# Performance

This project's performance goal is not to chase an absolute number (it depends on the machine and network), but to provide **quantifiable, comparable, reproducible** benchmarks and structured results.

Core idea:

- Use the same scripts to generate the payload and `.bpkg` (reproducible)
- Run multiple configurations through the same download flow (comparable)
- Emit JSON metrics (machine-readable / plottable / easy to include in the README)

## Run

```bash
./bench/run_bench.sh
```

Results are written to `bench/results/` (JSON).

Note: `bench/results/examples/` contains example-format files. Run the script to generate real data.

## Docker image size (record)

Build and inspect the image size:

```bash
docker build -t bytetide:local .
docker image inspect bytetide:local --format '{{.Size}}'
```

On my machine (Docker Desktop, arm64), `bytetide:local` is `30001789` bytes (≈ 30.0 MB / 28.6 MiB).

## Output fields (JSON)

- `throughput_MBps`: throughput (MB/s)
- `p95_ms` / `p99_ms`: end-to-end latency percentiles (ms)
- `cpu_pct`: CPU utilization (%)
- `event_loop_cpu_pct`: event loop (main thread) CPU utilization (%)
- `workers_cpu_pct`: worker threads CPU utilization (%) (roughly: `cpu_pct - event_loop_cpu_pct`)
- `rss_mb`: peak RSS (MB)
- `connections`: number of connections
- `concurrency`: pipeline concurrency
- `in_flight_requests_peak`: peak observed in-flight requests (useful to verify the pipeline is effective)
- `verify_mode`: `single` / `pool` (affects both chunk SHA256 verification and final Merkle Root verification; `pool` offloads SHA256 to the worker pool)

## What the bench script does

`bench/run_bench.sh` runs the following in a Docker environment:

1) Generate a fixed-size `payload.data` (default 4MiB)  
2) Start a `btided` seed  
3) Run `btidectl` multiple times with different parameters and emit JSON via `--metrics`  
4) Copy JSON into `bench/results/` with timestamps/params in filenames (for easy comparison)

## How to compare

Keep at least two comparable result sets (matches the M5 acceptance criteria in `DEVELOPMENT_PLAN.md`):

- `concurrency=1` vs `concurrency=16` (impact of pipeline concurrency on throughput/latency)
- `verify_mode=single` vs `verify_mode=pool` (single-thread verification vs worker-pool verification)

Optionally add a multi-peer set:

- `connections=1` vs `connections=3` (impact of scheduling and tail endgame)

## Quick aggregation (example)

Assuming you already have some result files:

```bash
ls bench/results/*.json
```

Use `jq` to select key columns:

```bash
jq -r '[.connections,.concurrency,.verify_mode,.throughput_MBps,.p95_ms,.p99_ms,.cpu_pct,.rss_mb,.in_flight_requests_peak] | @tsv' bench/results/*.json
```

## Notes

- `cpu_pct` is a rough estimate (process CPU time / wall time). In containers or on multi-core machines it's more useful for relative comparisons than absolute targets (multi-threaded runs may exceed 100%).
- `event_loop_cpu_pct` / `workers_cpu_pct` follow the same estimation and are mainly used to show that CPU-heavy work has been moved off the event loop and into the worker pool.
- `rss_mb` may be measured differently across platforms/runtimes (Linux CI vs local macOS). Compare within the same environment.
