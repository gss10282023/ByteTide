#!/bin/bash
echo 'Running tests for TC28'
echo "Test Case 28: .bpkg File Lacks Tab Character Before Hash Values"
cmd_args=$(<input28.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome28.out
then
    echo "Test lacks tab character before hash values failed"
else
    echo "Test lacks tab character before hash values passed"
fi