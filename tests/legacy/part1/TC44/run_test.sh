#!/bin/bash
echo 'Running tests for TC44'
echo "Test Case 44: Hash Values in Chunk Details Exceed 64 Characters in .bpkg File"
cmd_args=$(<input44.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome44.out
then
    echo "Test chunk hash values exceed 64 characters failed"
else
    echo "Test chunk hash values exceed 64 characters passed"
fi
