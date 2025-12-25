#include "../../include/utils/tree_utils.h"
#include <stddef.h>

// Function to assign keys to nodes in the Merkle tree
void assign_keys_to_merkle_tree(struct merkle_tree_node *node, int key)
{
    if (node == NULL)
    {
        return; // If the node is null, return
    }

    node->key = key; // Assign the key to the current node

    // Recursively assign keys to the left and right children
    assign_keys_to_merkle_tree(node->left, 2 * key);      // Left child's key is twice the parent's key
    assign_keys_to_merkle_tree(node->right, 2 * key + 1); // Right child's key is twice the parent's key + 1
}

// Function to print a single node
void print_node(struct merkle_tree_node *node)
{
    if (node == NULL)
    {
        printf("NULL\n");
        return;
    }

    printf("Node Key: %u, Level: %d, Is Leaf: %d, Is Valid: %d\n",
           node->key, node->level, node->is_leaf, node->is_valid);
    printf("Expected Hash: %s\n", node->expected_hash);
    printf("Computed Hash: %s\n", node->computed_hash);
}

// Recursive function to print the Merkle tree
void print_merkle_tree(struct merkle_tree_node *node)
{
    if (node == NULL)
        return;

    // Print the current node
    print_node(node);

    // Print left child if it exists
    if (node->left != NULL)
    {
        printf(" -> Left Child of Key %u: ", node->key);
        print_node(node->left);
    }
    else
    {
        printf(" -> Left Child of Key %u: NULL\n", node->key);
    }

    // Print right child if it exists
    if (node->right != NULL)
    {
        printf(" -> Right Child of Key %u: ", node->key);
        print_node(node->right);
    }
    else
    {
        printf(" -> Right Child of Key %u: NULL\n", node->key);
    }

    // Recursive print for children
    print_merkle_tree(node->left);
    print_merkle_tree(node->right);
}

// Function to free a Merkle tree node recursively
void free_merkle_tree_node(struct merkle_tree_node *node)
{
    if (node == NULL)
    {
        return; // If the node is NULL, simply return
    }

    free_merkle_tree_node(node->left);
    free_merkle_tree_node(node->right);

    pthread_mutex_destroy(&node->tree_lock);
    pthread_cond_destroy(&node->tree_cond);
    free(node);
}

// Function to free the entire Merkle tree structure
void free_merkle_tree(struct merkle_tree *mtree)
{
    if (mtree)
    {
        if (mtree->root)
        {
            free_merkle_tree_node(mtree->root);
        }
        free(mtree);
    }
}
