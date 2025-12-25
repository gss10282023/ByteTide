#!/bin/bash
echo 'Running tests for TC22'
echo "Test Case 22: nhashes: Identifier in .bpkg File with Number Exceeding uint_32 Range"
cmd_args=$(<input22.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome22.out
then
    echo "Test nhashes: exceeds uint_32 range failed"
else
    echo "Test nhashes: exceeds uint_32 range passed"
fi