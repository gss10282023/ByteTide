#!/bin/bash
echo 'Running tests for TC17'
echo "Test Case 17: size: Identifier in .bpkg File with Decimal Number"
cmd_args=$(<input17.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome17.out
then
    echo "Test size: decimal number failed"
else
    echo "Test size: decimal number passed"
fi