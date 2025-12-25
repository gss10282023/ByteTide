#!/bin/bash
echo 'Running tests for TC58'
echo "Test Case 58: Get Minimum Completed Hashes from a Completed Merkle Tree"
cmd_args=$(<input58.in)

if ! ../../../../pkgmain $cmd_args | diff -q - outcome58.out
then
    echo "Test get minimum completed hashes from completed Merkle tree failed"
else
    echo "Test get minimum completed hashes from completed Merkle tree passed"
fi
