#!/bin/bash
echo 'Running tests for TC42'
echo "Test Case 42: chunks: Identifier in .bpkg File with Subsequent Content in One Line"
cmd_args=$(<input42.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome42.out
then
    echo "Test chunks: subsequent content in one line failed"
else
    echo "Test chunks: subsequent content in one line passed"
fi
