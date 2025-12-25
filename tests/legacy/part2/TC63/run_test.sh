#!/bin/bash
echo 'Running tests for TC63'
echo "Test Case 63: max_peers in config.cfg is Less Than 1"


../../../../btide config.cfg
exit_code=$?

if [ $exit_code -eq 4 ]; then
    echo "Test max_peers in config.cfg is less than 1 passed"
else
    echo "Test max_peers in config.cfg is less than 1 failed"
fi
