#!/bin/bash
echo 'Running tests for TC02'
echo "Test Case 2: Incorrect Text Content for ident: Identifier in .bpkg File"
cmd_args=$(<input02.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome02.out
then
    echo "Test incorrect ident: content failed"
else
    echo "Test incorrect ident: content passed"
fi