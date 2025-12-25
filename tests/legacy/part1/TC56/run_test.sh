#!/bin/bash
echo 'Running tests for TC56'
echo "Test Case 56: Number of Chunk Values Does Not Match Number Specified After nchunks: in .bpkg File"
cmd_args=$(<input56.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome56.out
then
    echo "Test number of chunk values mismatch failed"
else
    echo "Test number of chunk values mismatch passed"
fi
