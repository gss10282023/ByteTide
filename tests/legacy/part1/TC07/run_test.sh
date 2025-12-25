#!/bin/bash
echo 'Running tests for TC07'
echo "Test Case 7: Incorrect Text Content of filename: Identifier in .bpkg File"
cmd_args=$(<input07.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome07.out
then
    echo "Test incorrect filename: content failed"
else
    echo "Test incorrect filename: content passed"
fi