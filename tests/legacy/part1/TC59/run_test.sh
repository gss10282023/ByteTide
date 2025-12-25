#!/bin/bash
echo 'Running tests for TC59'
echo "Test Case 59: Get Minimum Completed Hashes from an Incomplete Merkle Tree"
cmd_args=$(<input59.in)

# 创建临时文件来存储实际输出
actual_output=$(mktemp)
../../../../pkgmain $cmd_args > "$actual_output"

# 使用 diff -u 输出详细差异
if ! diff -u "$actual_output" outcome59.out
then
    echo "Test get minimum completed hashes from incomplete Merkle tree failed"
else
    echo "Test get minimum completed hashes from incomplete Merkle tree passed"
fi

# 删除临时文件
rm "$actual_output"
