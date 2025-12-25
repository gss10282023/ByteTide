#!/bin/bash
echo 'Running tests for TC36'
echo "Test Case 36: nchunks: Identifier in .bpkg File with Non-Numeric Content"
cmd_args=$(<input36.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome36.out
then
    echo "Test nchunks: non-numeric content failed"
else
    echo "Test nchunks: non-numeric content passed"
fi
