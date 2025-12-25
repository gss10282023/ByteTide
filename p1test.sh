#!/bin/bash

for i in $(seq -w 1 61); do
  if [ "$i" = "09" ] || [ "$i" = "10" ]; then
    continue
  fi
  (cd "tests/legacy/part1/TC$i" && ./run_test.sh)
done
