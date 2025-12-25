#!/bin/bash
echo 'Running tests for TC25'
echo "Test Case 25: Missing hashes: Identifier in .bpkg File"
cmd_args=$(<input25.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome25.out
then
    echo "Test missing hashes: identifier failed"
else
    echo "Test missing hashes: identifier passed"
fi