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

DEMO_DIR="${ROOT_DIR}/.tmp/demo"
rm -rf "${DEMO_DIR}"
mkdir -p "${DEMO_DIR}"

echo "[demo] preparing demo data..."
dd if=/dev/zero of="${DEMO_DIR}/payload.data" bs=1024 count=128 status=none

echo "[demo] running docker compose demo..."
compose() { DEMO_DIR="${DEMO_DIR}" "${COMPOSE[@]}" -f "${ROOT_DIR}/docker-compose.yml" "$@"; }
trap 'compose down -v --remove-orphans >/dev/null 2>&1 || true' EXIT

compose up --build --abort-on-container-exit --exit-code-from btidectl

echo "VERIFY OK"
