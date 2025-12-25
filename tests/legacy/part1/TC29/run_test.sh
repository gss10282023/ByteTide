#!/bin/bash
echo 'Running tests for TC29'
echo "Test Case 29: Hash Values in .bpkg File Exceed 64 Characters"
cmd_args=$(<input29.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome29.out
then
    echo "Test hash values exceed 64 characters failed"
else
    echo "Test hash values exceed 64 characters passed"
fi