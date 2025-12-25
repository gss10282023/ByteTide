#!/bin/bash
echo 'Running tests for TC12'
echo "Test Case 12: Missing size: Identifier in .bpkg File"
cmd_args=$(<input12.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome12.out
then
    echo "Test missing size: identifier failed"
else
    echo "Test missing size: identifier passed"
fi