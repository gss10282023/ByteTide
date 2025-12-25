#!/bin/bash
echo 'Running tests for TC16'
echo "Test Case 16: size: Identifier in .bpkg File with Number Exceeding uint_32 Range"
cmd_args=$(<input16.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome16.out
then
    echo "Test size: exceeds uint_32 range failed"
else
    echo "Test size: exceeds uint_32 range passed"
fi