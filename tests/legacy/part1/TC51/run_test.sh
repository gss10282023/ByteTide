#!/bin/bash
echo 'Running tests for TC51'
echo "Test Case 51: Off_set in Chunk Details Exceeds uint_32 Range in .bpkg File"
cmd_args=$(<input51.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome51.out
then
    echo "Test Off_set exceeds uint_32 range failed"
else
    echo "Test Off_set exceeds uint_32 range passed"
fi
