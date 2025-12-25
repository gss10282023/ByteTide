#!/bin/bash
echo 'Running tests for TC13'
echo "Test Case 13: Incorrect Text Content of size: Identifier in .bpkg File"
cmd_args=$(<input13.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome13.out
then
    echo "Test incorrect size: content failed"
else
    echo "Test incorrect size: content passed"
fi