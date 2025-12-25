#!/bin/bash
echo 'Running tests for TC32'
echo "Test Case 32: Number of Hash Values in .bpkg File Does Not Match Number Specified After nhashes:"
cmd_args=$(<input32.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome32.out
then
    echo "Test hash count mismatch failed"
else
    echo "Test hash count mismatch passed"
fi
