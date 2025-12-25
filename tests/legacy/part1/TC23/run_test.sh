#!/bin/bash
echo 'Running tests for TC23'
echo "Test Case 23: nhashes: Identifier in .bpkg File with Decimal Number"
cmd_args=$(<input23.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome23.out
then
    echo "Test nhashes: decimal number failed"
else
    echo "Test nhashes: decimal number passed"
fi