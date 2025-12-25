#!/bin/bash
echo 'Running tests for TC03'
echo "Test Case 3: ident: Identifier Present in .bpkg File, But No Content Following"
cmd_args=$(<input03.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome03.out
then
    echo "Test ident: without content failed"
else
    echo "Test ident: without content passed"
fi