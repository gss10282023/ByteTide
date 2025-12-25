

#ifndef TREE_UTILS_H
#define TREE_UTILS_H
#include "../tree/merkletree.h"
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>

// Function to assign keys to nodes in the Merkle tree
void assign_keys_to_merkle_tree(struct merkle_tree_node *node, int key);

// Function to print a single node
void print_node(struct merkle_tree_node *node);

// Recursive function to print the Merkle tree
void print_merkle_tree(struct merkle_tree_node *node);

// Function to free a Merkle tree node recursively
void free_merkle_tree_node(struct merkle_tree_node *node);

// Function to free the entire Merkle tree structure
void free_merkle_tree(struct merkle_tree *mtree);

#endif // TREE_UTILS_H
