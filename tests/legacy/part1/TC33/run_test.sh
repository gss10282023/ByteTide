#!/bin/bash
echo 'Running tests for TC33'
echo "Test Case 33: Missing nchunks: Identifier in .bpkg File"
cmd_args=$(<input33.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome33.out
then
    echo "Test missing nchunks: identifier failed"
else
    echo "Test missing nchunks: identifier passed"
fi
