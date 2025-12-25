#!/bin/bash
echo 'Running tests for TC04'
echo "Test Case 4: Non-Hexadecimal Characters Following ident: Identifier in .bpkg File"
cmd_args=$(<input04.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome04.out
then
    echo "Test non-hexadecimal ident: content failed"
else
    echo "Test non-hexadecimal ident: content passed"
fi