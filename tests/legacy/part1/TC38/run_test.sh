#!/bin/bash
echo 'Running tests for TC38'
echo "Test Case 38: nchunks: Identifier in .bpkg File with Decimal Number"
cmd_args=$(<input38.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome38.out
then
    echo "Test nchunks: decimal number failed"
else
    echo "Test nchunks: decimal number passed"
fi
