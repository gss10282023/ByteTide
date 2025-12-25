#!/bin/bash
echo 'Running tests for TC19'
echo "Test Case 19: Incorrect Text Content of nhashes: Identifier in .bpkg File"
cmd_args=$(<input19.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome19.out
then
    echo "Test incorrect nhashes: content failed"
else
    echo "Test incorrect nhashes: content passed"
fi