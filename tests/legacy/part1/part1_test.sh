#!/usr/bin/env bash

BASE_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

for i in $(seq -w 1 61); do
  if [[ "$i" == "09" || "$i" == "10" ]]; then
    continue
  fi
  (cd "${BASE_DIR}/TC$i" && ./run_test.sh)
done
