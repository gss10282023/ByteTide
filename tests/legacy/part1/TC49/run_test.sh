#!/bin/bash
echo 'Running tests for TC49'
echo "Test Case 49: Empty Lines Between Chunk Lines in .bpkg File"
cmd_args=$(<input49.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome49.out
then
    echo "Test empty lines between chunk lines failed"
else
    echo "Test empty lines between chunk lines passed"
fi
