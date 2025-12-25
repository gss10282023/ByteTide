#!/bin/bash
echo 'Running tests for TC37'
echo "Test Case 37: nchunks: Identifier in .bpkg File with Number Exceeding uint_32 Range"
cmd_args=$(<input37.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome37.out
then
    echo "Test nchunks: exceeds uint_32 range failed"
else
    echo "Test nchunks: exceeds uint_32 range passed"
fi
