#!/bin/bash
echo 'Running tests for TC52'
echo "Test Case 52: Off_set in Chunk Details Exceeds File Size in .bpkg File"
cmd_args=$(<input52.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome52.out
then
    echo "Test Off_set exceeds file size failed"
else
    echo "Test Off_set exceeds file size passed"
fi
