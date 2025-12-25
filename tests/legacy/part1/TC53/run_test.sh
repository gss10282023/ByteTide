#!/bin/bash
echo 'Running tests for TC53'
echo "Test Case 53: Sum of Off_set and Size in Chunk Details Exceeds File Size in .bpkg File"
cmd_args=$(<input53.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome53.out
then
    echo "Test sum of Off_set and size exceeds file size failed"
else
    echo "Test sum of Off_set and size exceeds file size passed"
fi
