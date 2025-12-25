#!/bin/bash
echo 'Running tests for TC15'
echo "Test Case 15: size: Identifier in .bpkg File with Non-Numeric Content"
cmd_args=$(<input15.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome15.out
then
    echo "Test size: non-numeric content failed"
else
    echo "Test size: non-numeric content passed"
fi