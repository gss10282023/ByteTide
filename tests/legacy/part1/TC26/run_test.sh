#!/bin/bash
echo 'Running tests for TC26'
echo "Test Case 26: Incorrect Text Content of hashes: Identifier in .bpkg File"
cmd_args=$(<input26.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome26.out
then
    echo "Test incorrect hashes: content failed"
else
    echo "Test incorrect hashes: content passed"
fi