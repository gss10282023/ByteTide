#!/bin/bash
echo 'Running tests for TC40'
echo "Test Case 40: Missing chunks: Identifier in .bpkg File"
cmd_args=$(<input40.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome40.out
then
    echo "Test missing chunks: identifier failed"
else
    echo "Test missing chunks: identifier passed"
fi
