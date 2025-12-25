#!/bin/bash
echo 'Running tests for TC39'
echo "Test Case 39: nchunks: Identifier in .bpkg File with Invalid Tree Structure"
cmd_args=$(<input39.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome39.out
then
    echo "Test nchunks: invalid tree structure failed"
else
    echo "Test nchunks: invalid tree structure passed"
fi
