#!/bin/bash
echo 'Running tests for TC61'
echo "Test Case 61: Verify Existence of .data File"
cmd_args=$(<input61.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome61.out
then
    echo "Test verify existence of .data file failed"
else
    echo "Test verify existence of .data file passed"
fi
