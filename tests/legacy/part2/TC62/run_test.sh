#!/bin/bash
echo 'Running tests for TC62'
echo "Test Case 62: directory in config.cfg is a File"


../../../../btide config.cfg
exit_code=$?

if [ $exit_code -eq 3 ]; then
    echo "Test directory in config.cfg is a file passed"
else
    echo "Test directory in config.cfg is a file failed"
fi
