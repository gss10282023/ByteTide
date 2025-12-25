#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

if ! command -v docker >/dev/null 2>&1; then
  echo "docker not found"
  exit 1
fi
if ! docker info >/dev/null 2>&1; then
  echo "docker daemon not running (try starting Docker Desktop)"
  exit 1
fi

if docker compose version >/dev/null 2>&1; then
  COMPOSE=(docker compose)
elif command -v docker-compose >/dev/null 2>&1; then
  COMPOSE=(docker-compose)
else
  echo "docker compose not found (need docker compose v2 or docker-compose v1)"
  exit 1
fi

DEMO_DIR="${ROOT_DIR}/.tmp/rarest"
rm -rf "${DEMO_DIR}"
mkdir -p "${DEMO_DIR}"

echo "[rarest] preparing payload (128KiB => 32 chunks @ 4KiB)..."
dd if=/dev/zero of="${DEMO_DIR}/payload.data" bs=1024 count=128 status=none

echo "[rarest] preparing seed availability bitsets..."
# For 32 chunks, bitset is 4 bytes (LSB-first in each byte).
# seed2: chunks 0-15
printf '\xff\xff\x00\x00' > "${DEMO_DIR}/state_seed2.bin"
# seed3: chunks 24-31
printf '\x00\x00\x00\xff' > "${DEMO_DIR}/state_seed3.bin"

export DEMO_DIR

compose() { "${COMPOSE[@]}" -f "${ROOT_DIR}/docker-compose.rarest.yml" "$@"; }
trap 'compose down -v --remove-orphans >/dev/null 2>&1 || true' EXIT

echo "[rarest] starting 3 seeds..."
compose up -d --build btided_full btided_left btided_tail

echo "[rarest] downloading with rarest-first (endgame enabled by default)..."
compose run --no-deps --rm btidectl bash -lc \
  "while [ ! -f /work/payload.bpkg ]; do sleep 0.05; done; btidectl --peer btided_full:9000 --peer btided_left:9001 --peer btided_tail:9002 --bpkg /work/payload.bpkg --out /work/out --concurrency 16 --strategy rarest"

echo "VERIFY OK"
