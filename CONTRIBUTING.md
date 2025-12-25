# Contributing

## Build

- Debug: `make debug`
- Release: `make release`

## Tests

- Unit tests: `make test-unit`
- Sanitizers: `make test-asan` / `make test-ubsan`
- Part1 regression tests: `make p1tests` (legacy)
- Integration demo: `./scripts/demo.sh`
- Resume test: `./scripts/test_resume.sh`
- Corrupt-chunk test: `./scripts/test_corrupt_chunk.sh`
- Multi-peer rarest-first demo: `./scripts/demo_rarest.sh` (or `make demo-rarest`)

## Style

- Keep changes focused and minimal.
- Prefer small PRs with clear descriptions and test coverage where applicable.
