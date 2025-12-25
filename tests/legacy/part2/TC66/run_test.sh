#!/bin/bash
echo 'Running tests for TC66'
echo "Test Case 66: port in config.cfg is Less Than 1024"

../../../../btide config.cfg
exit_code=$?

if [ $exit_code -eq 5 ]; then
    echo "Test port in config.cfg is less than 1024 passed"
else
    echo "Test port in config.cfg is less than 1024 failed"
fi
