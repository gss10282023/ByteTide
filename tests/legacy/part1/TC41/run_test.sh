#!/bin/bash
echo 'Running tests for TC41'
echo "Test Case 41: Incorrect Text Content of chunks: Identifier in .bpkg File"
cmd_args=$(<input41.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome41.out
then
    echo "Test incorrect chunks: content failed"
else
    echo "Test incorrect chunks: content passed"
fi
