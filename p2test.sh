#!/bin/bash

# Loop through test cases 62 to 68
for i in $(seq -w 62 68); do
  (cd "tests/legacy/part2/TC$i" && ./run_test.sh)
done
