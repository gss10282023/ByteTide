#!/bin/bash
echo 'Running tests for TC45'
echo "Test Case 45: Hash Values in Chunk Details Are Less Than 64 Characters in .bpkg File"
cmd_args=$(<input45.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome45.out
then
    echo "Test chunk hash values less than 64 characters failed"
else
    echo "Test chunk hash values less than 64 characters passed"
fi
