#!/bin/bash
echo 'Running tests for TC27'
echo "Test Case 27: hashes: Identifier in .bpkg File with Subsequent Content in One Line"
cmd_args=$(<input27.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome27.out
then
    echo "Test hashes: subsequent content in one line failed"
else
    echo "Test hashes: subsequent content in one line passed"
fi