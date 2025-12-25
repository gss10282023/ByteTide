#!/bin/bash
echo 'Running tests for TC57'
echo "Test Case 57: Retrieve All Hashes from a Merkle Tree"
cmd_args=$(<input57.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome57.out
then
    echo "Test retrieve all hashes from Merkle tree failed"
else
    echo "Test retrieve all hashes from Merkle tree passed"
fi
