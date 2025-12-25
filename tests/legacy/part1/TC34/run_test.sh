#!/bin/bash
echo 'Running tests for TC34'
echo "Test Case 34: Incorrect Text Content of nchunks: Identifier in .bpkg File"
cmd_args=$(<input34.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome34.out
then
    echo "Test incorrect nchunks: content failed"
else
    echo "Test incorrect nchunks: content passed"
fi
