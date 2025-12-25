#!/bin/bash
echo 'Running tests for TC08'
echo "Test Case 8: filename: Identifier Present in .bpkg File, But No Content Following"
cmd_args=$(<input08.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome08.out
then
    echo "Test filename: without content failed"
else
    echo "Test filename: without content passed"
fi