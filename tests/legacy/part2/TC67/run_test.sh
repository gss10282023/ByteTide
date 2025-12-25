#!/bin/bash
echo 'Running tests for TC67'
echo "Test Case 67: config.cfg has an Extra Line"

if ../../../../btide config.cfg 2> error_output.txt
then
    echo "Test config.cfg has an extra line failed"
else
    if diff -q error_output.txt expected_error67.txt; then
        echo "Test config.cfg has an extra line passed"
    else
        echo "Test config.cfg has an extra line failed"
    fi
fi
