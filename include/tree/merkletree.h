#ifndef MERKLE_TREE_H
#define MERKLE_TREE_H

#include <stddef.h>
#include <pthread.h>

#define SHA256_HEXLEN (64)

struct merkle_tree_node
{
    unsigned int key;                  // Stores the node number
    char value[2 * SHA256_HEXLEN + 1]; // Stores the concatenation of computed_hash values from left and right nodes, assuming SHA256_HEXLEN is 64 bytes
    struct merkle_tree_node *left;
    struct merkle_tree_node *right;
    int is_leaf;
    char expected_hash[SHA256_HEXLEN + 1];
    char computed_hash[SHA256_HEXLEN + 1];
    int level;    // Represents the height of the node in the Merkle tree,
                  // the root node is 1
    int is_valid; // Flag to indicate whether the data block is intact, i.e., expected_hash equals computed_hash
    pthread_mutex_t tree_lock;
    pthread_cond_t tree_cond;
};

struct merkle_tree
{
    struct merkle_tree_node *root;
    size_t n_nodes;
};

#endif
