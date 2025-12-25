#!/bin/bash
echo 'Running tests for TC65'
echo "Test Case 65: port in config.cfg is Greater Than 65535"


../../../../btide config.cfg
exit_code=$?

if [ $exit_code -eq 5 ]; then
    echo "Test port in config.cfg is greater than 65535 passed"
else
    echo "Test port in config.cfg is greater than 65535 failed"
fi
