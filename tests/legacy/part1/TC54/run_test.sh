#!/bin/bash
echo 'Running tests for TC54'
echo "Test Case 54: Non-Numeric Size in Chunk Details in .bpkg File"
cmd_args=$(<input54.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome54.out
then
    echo "Test non-numeric size in chunk details failed"
else
    echo "Test non-numeric size in chunk details passed"
fi
