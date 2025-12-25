#!/bin/bash
echo 'Running tests for TC01'
echo "Test Case 1: Missing ident: Identifier in .bpkg File"
cmd_args=$(<input01.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome01.out
then
    echo "Test invalid missing ident: identifier failed"
else
    echo "Test invalid missing ident: identifier passed"
fi