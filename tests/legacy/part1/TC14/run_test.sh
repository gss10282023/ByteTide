#!/bin/bash
echo 'Running tests for TC14'
echo "Test Case 14: size: Identifier Present in .bpkg File, But No Content Following"
cmd_args=$(<input14.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome14.out
then
    echo "Test size: without content failed"
else
    echo "Test size: without content passed"
fi