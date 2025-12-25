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

BENCH_TMP="${ROOT_DIR}/.tmp/bench"
RESULTS_DIR="${ROOT_DIR}/bench/results"

rm -rf "${BENCH_TMP}"
mkdir -p "${BENCH_TMP}"
mkdir -p "${RESULTS_DIR}"

echo "[bench] preparing payload..."
dd if=/dev/zero of="${BENCH_TMP}/payload.data" bs=1024 count=4096 status=none

export DEMO_DIR="${BENCH_TMP}"

compose() { "${COMPOSE[@]}" -f "${ROOT_DIR}/docker-compose.yml" "$@"; }
trap 'compose down -v --remove-orphans >/dev/null 2>&1 || true' EXIT

echo "[bench] starting seed..."
compose up -d --build btided

run_case() {
  local concurrency="$1"
  local verify_mode="$2"
  local ts
  ts="$(date +%Y%m%d_%H%M%S)"

  local outdir="/work/out_${concurrency}_${verify_mode}"
  local metrics="/work/metrics_${concurrency}_${verify_mode}.json"

  echo "[bench] run: concurrency=${concurrency} verify_mode=${verify_mode}"
  compose run --no-deps --rm btidectl bash -lc \
    "rm -rf \"${outdir}\" && while [ ! -f /work/payload.bpkg ]; do sleep 0.05; done; btidectl --peer btided:9000 --bpkg /work/payload.bpkg --out \"${outdir}\" --concurrency \"${concurrency}\" --verify-mode \"${verify_mode}\" --metrics \"${metrics}\""

  cp "${BENCH_TMP}/metrics_${concurrency}_${verify_mode}.json" "${RESULTS_DIR}/run_${ts}_c${concurrency}_${verify_mode}.json"
}

run_case 1 pool
run_case 16 pool
run_case 16 single

echo "[bench] results in: ${RESULTS_DIR}"
