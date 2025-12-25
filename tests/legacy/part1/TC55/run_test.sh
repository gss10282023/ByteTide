#!/bin/bash
echo 'Running tests for TC55'
echo "Test Case 55: Size in Chunk Details Exceeds uint_32 Range in .bpkg File"
cmd_args=$(<input55.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome55.out
then
    echo "Test size exceeds uint_32 range failed"
else
    echo "Test size exceeds uint_32 range passed"
fi
