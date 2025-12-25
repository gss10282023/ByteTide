#!/bin/bash
echo 'Running tests for TC47'
echo "Test Case 47: Missing Comma in Chunk Details of .bpkg File"
cmd_args=$(<input47.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome47.out
then
    echo "Test missing comma in chunk details failed"
else
    echo "Test missing comma in chunk details passed"
fi
