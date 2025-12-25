#!/bin/bash
echo 'Running tests for TC50'
echo "Test Case 50: Non-Numeric Off_set in Chunk Details of .bpkg File"
cmd_args=$(<input50.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome50.out
then
    echo "Test non-numeric Off_set in chunk details failed"
else
    echo "Test non-numeric Off_set in chunk details passed"
fi
