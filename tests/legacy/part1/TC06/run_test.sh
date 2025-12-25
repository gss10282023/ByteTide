#!/bin/bash
echo 'Running tests for TC06'
echo "Test Case 6: Missing filename: Identifier in .bpkg File"
cmd_args=$(<input06.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome06.out
then
    echo "Test missing filename: identifier failed"
else
    echo "Test missing filename: identifier passed"
fi