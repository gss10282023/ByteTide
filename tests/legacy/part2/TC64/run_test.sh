#!/bin/bash
echo 'Running tests for TC64'
echo "Test Case 64: max_peers in config.cfg is Greater Than 2048"


../../../../btide config.cfg
exit_code=$?

if [ $exit_code -eq 4 ]; then
    echo "Test max_peers in config.cfg is greater than 2048 passed"
else
    echo "Test max_peers in config.cfg is greater than 2048 failed"
fi
