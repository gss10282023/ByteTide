#!/bin/bash
echo 'Running tests for TC24'
echo "Test Case 24: nhashes: Identifier in .bpkg File with Invalid Tree Structure"
cmd_args=$(<input24.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome24.out
then
    echo "Test nhashes: invalid tree structure failed"
else
    echo "Test nhashes: invalid tree structure passed"
fi