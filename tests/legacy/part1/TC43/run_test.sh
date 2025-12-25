#!/bin/bash
echo 'Running tests for TC43'
echo "Test Case 43: No Tab Character Before Chunk Values in .bpkg File"
cmd_args=$(<input43.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome43.out
then
    echo "Test no tab character before chunk values failed"
else
    echo "Test no tab character before chunk values passed"
fi
