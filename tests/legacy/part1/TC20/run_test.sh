#!/bin/bash
echo 'Running tests for TC20'
echo "Test Case 20: nhashes: Identifier Present in .bpkg File, But No Content Following"
cmd_args=$(<input20.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome20.out
then
    echo "Test nhashes: without content failed"
else
    echo "Test nhashes: without content passed"
fi