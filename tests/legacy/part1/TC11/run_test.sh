#!/bin/bash
echo 'Running tests for TC11'
echo "Test Case 11: filename: Identifier in .bpkg File Exceeds 256 Characters"
cmd_args=$(<input11.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome11.out
then
    echo "Test filename: exceeds 256 characters failed"
else
    echo "Test filename: exceeds 256 characters passed"
fi