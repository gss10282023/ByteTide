#!/bin/bash
echo 'Running tests for TC21'
echo "Test Case 21: nhashes: Identifier in .bpkg File with Non-Numeric Content"
cmd_args=$(<input21.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome21.out
then
    echo "Test nhashes: non-numeric content failed"
else
    echo "Test nhashes: non-numeric content passed"
fi