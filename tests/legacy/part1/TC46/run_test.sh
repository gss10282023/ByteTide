#!/bin/bash
echo 'Running tests for TC46'
echo "Test Case 46: Non-Hexadecimal Characters in Hash Values of Chunk Details in .bpkg File"
cmd_args=$(<input46.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome46.out
then
    echo "Test non-hexadecimal chunk hash values failed"
else
    echo "Test non-hexadecimal chunk hash values passed"
fi
