#!/bin/bash
echo 'Running tests for TC30'
echo "Test Case 30: Hash Values in .bpkg File Are Less Than 64 Characters"
cmd_args=$(<input30.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome30.out
then
    echo "Test hash values less than 64 characters failed"
else
    echo "Test hash values less than 64 characters passed"
fi