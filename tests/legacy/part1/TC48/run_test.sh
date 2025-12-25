#!/bin/bash
echo 'Running tests for TC48'
echo "Test Case 48: Only Two Commas in Chunk Details of .bpkg File"
cmd_args=$(<input48.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome48.out
then
    echo "Test only two commas in chunk details failed"
else
    echo "Test only two commas in chunk details passed"
fi
