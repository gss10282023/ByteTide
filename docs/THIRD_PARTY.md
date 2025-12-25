# Third-party materials

This document tracks third-party code or assets included in this repository (and any coursework-provided items that should not be redistributed).

## Included third-party code

- `include/crypt/sha256.h`, `src/crypt/sha256.c`
  - Source: https://github.com/LekKit/sha256 (sha256.h / sha256.c)
  - License: MIT
  - License text: `third_party/licenses/LekKit-sha256-MIT.txt`

## Removed / not redistributed

- `resources/pkgmake`, `resources/pktval`, `resources/sha256chk`
  - Type: prebuilt Linux ELF binaries
  - Source: coursework tooling (license unknown)
  - Handling: not included in this repo; replaced by the in-repo `pkgmake` implementation (`src/pkgmake.c`).

## Coursework-derived materials (review before publishing)

- `tests/legacy/part1/*`, `tests/legacy/part2/*`
  - Type: legacy regression tests and test vectors created during the coursework iteration of this project.
  - License: assumed to be covered by this repository’s `LICENSE` unless your course/institution requires otherwise.
  - Handling: kept for local verification and CI; remove them if you are not allowed to redistribute coursework artifacts.

## Notes

- `resources/pkgs/*` are example `.bpkg` and payload data files; only publish them if you generated them yourself.
