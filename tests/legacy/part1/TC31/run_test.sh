#!/bin/bash
echo 'Running tests for TC31'
echo "Test Case 31: Non-Hexadecimal Characters in Hash Values of .bpkg File"
cmd_args=$(<input31.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome31.out
then
    echo "Test non-hexadecimal hash values failed"
else
    echo "Test non-hexadecimal hash values passed"
fi
