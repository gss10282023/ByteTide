#!/bin/bash
echo 'Running tests for TC05'
echo "Test Case 5: Content Following ident: Identifier in .bpkg File Exceeds 1024 Hexadecimal Characters"
cmd_args=$(<input05.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome05.out
then
    echo "Test ident: content exceeds 1024 chars failed"
else
    echo "Test ident: content exceeds 1024 chars passed"
fi