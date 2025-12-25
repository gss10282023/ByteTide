#!/bin/bash
echo 'Running tests for TC60'
echo "Test Case 60: Retrieve All Chunks from the Tree"
cmd_args=$(<input60.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome60.out
then
    echo "Test retrieve all chunks from Merkle tree failed"
else
    echo "Test retrieve all chunks from Merkle tree passed"
fi
