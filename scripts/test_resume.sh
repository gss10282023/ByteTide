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

DEMO_DIR="${ROOT_DIR}/.tmp/resume"
rm -rf "${DEMO_DIR}"
mkdir -p "${DEMO_DIR}"

echo "[resume] preparing data..."
dd if=/dev/zero of="${DEMO_DIR}/payload.data" bs=1024 count=1024 status=none

export DEMO_DIR

compose() { "${COMPOSE[@]}" -f "${ROOT_DIR}/docker-compose.yml" "$@"; }
trap 'compose down -v --remove-orphans >/dev/null 2>&1 || true' EXIT

echo "[resume] starting seed..."
compose up -d --build btided

for round in 1 2 3; do
  echo "[resume] round ${round}: start download then kill..."
  compose run --name "btide_resume_client_${round}" --no-deps -d btidectl \
    bash -lc "rm -rf /work/out && while [ ! -f /work/payload.bpkg ]; do sleep 0.05; done; btidectl --peer btided:9000 --bpkg /work/payload.bpkg --out /work/out --concurrency 16 --delay-ms 50"

  sleep 0.6
  docker kill "btide_resume_client_${round}" >/dev/null 2>&1 || true
  docker rm -f "btide_resume_client_${round}" >/dev/null 2>&1 || true

  echo "[resume] round ${round}: resume download..."
  compose run --no-deps --rm btidectl \
    bash -lc "while [ ! -f /work/payload.bpkg ]; do sleep 0.05; done; btidectl --peer btided:9000 --bpkg /work/payload.bpkg --out /work/out --concurrency 16"
done

echo "[resume] OK"
