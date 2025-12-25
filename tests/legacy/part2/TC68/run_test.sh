#!/bin/bash
echo 'Running tests for TC68'
echo "Test Case 68: config.cfg is Missing a Line"

if ../../../../btide config.cfg 2> error_output.txt
then
    echo "Test config.cfg is missing a line failed"
else
    if diff -q error_output.txt expected_error68.txt; then
        echo "Test config.cfg is missing a line passed"
    else
        echo "Test config.cfg is missing a line failed"
    fi
fi
