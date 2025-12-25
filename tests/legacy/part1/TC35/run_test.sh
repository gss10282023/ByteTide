#!/bin/bash
echo 'Running tests for TC35'
echo "Test Case 35: nchunks: Identifier Present in .bpkg File, But No Content Following"
cmd_args=$(<input35.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome35.out
then
    echo "Test nchunks: without content failed"
else
    echo "Test nchunks: without content passed"
fi
