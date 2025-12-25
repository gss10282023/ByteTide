#!/bin/bash
echo 'Running tests for TC18'
echo "Test Case 18: Missing nhashes: Identifier in .bpkg File"
cmd_args=$(<input18.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome18.out
then
    echo "Test missing nhashes: identifier failed"
else
    echo "Test missing nhashes: identifier passed"
fi