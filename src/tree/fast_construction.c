#include "../../include/tree/fast_construction.h"

// Function to create a new Merkle tree node
struct merkle_tree_node *create_node(unsigned int key, int level)
{
    struct merkle_tree_node *node = malloc(sizeof(struct merkle_tree_node));
    if (node == NULL)
    {
        perror("Memory allocation failed.");
        exit(EXIT_FAILURE);
    }
    memset(node, 0, sizeof(struct merkle_tree_node));
    node->key = key;
    node->level = level;
    

    // Initialize mutex and condition variable
    pthread_mutex_init(&node->tree_lock, NULL);
    pthread_cond_init(&node->tree_cond, NULL);

    return node;
}

// Recursive function to initialize the Merkle tree
void init_merkle_tree(struct merkle_tree_node **node, unsigned int key, int current_level, int max_level)
{
    if (current_level > max_level)
        return;

    *node = create_node(key, current_level);

    if (current_level == max_level)
    {
        (*node)->is_leaf = 1;
    }
    else
    {
        init_merkle_tree(&((*node)->left), 2 * key, current_level + 1, max_level);
        init_merkle_tree(&((*node)->right), 2 * key + 1, current_level + 1, max_level);
    }
}

// Function to initialize the merkle_tree struct
void create_merkle_tree(struct merkle_tree *tree, int height)
{
    if (tree == NULL || height < 1)
    {
        fprintf(stderr, "Invalid tree or height.\n");
        return;
    }
    tree->n_nodes = 0;
    init_merkle_tree(&(tree->root), 1, 1, height); // Start with root key as 1
}

// This function recursively initializes all leaf nodes in a Merkle tree.
// It specifically handles both leaf and internal nodes by setting up
// expected and computed SHA256 hashes in leaf nodes and setting up expected SHA256 hashes in internal nodes
// to verify the integrity of data chunks.
//
// Parameters:
//   - obj: Pointer to a Bpkg_obj structure which contains information about
//          the file and the height of the Merkle tree.
//   - node: Pointer to the current node in the Merkle tree that is being processed.
//   - hashs_array: Array of hashes.
//   - chunks_array: Array of chunks.
void initialize_all_leaf_nodes(Bpkg_obj *obj, struct merkle_tree_node *node, Hashs **hashs_array, Chunk **chunks_array)
{
    // If the node is NULL, return immediately as there's nothing to process.
    if (node == NULL)
        return;

    // Check if the current node is a leaf node.
    if (node->is_leaf)
    {
        // Retrieve the unique key for this node.
        int node_key = node->key;

        // Calculate the number of non-leaf nodes in the tree.
        int non_leaf_nodes = (1 << (obj->tree_height - 1)) - 1;

        // Determine the corresponding index in the chunks array for this node.
        int index_in_chunks_array = node_key - non_leaf_nodes - 1;

        // Copy the expected hash for this node from the chunks array.
        strncpy(node->expected_hash, chunks_array[index_in_chunks_array]->hash, SHA256_HEXLEN);
        node->expected_hash[SHA256_HEXLEN] = '\0';

        // Prepare a buffer for storing the computed hash.
        char output[SHA256_CHUNK_SZ + 1] = {0};

        // Read the file segment corresponding to this node's data chunk.
        char *input = read_file_segment(obj->filename, chunks_array[index_in_chunks_array]->offset, chunks_array[index_in_chunks_array]->size);

        // If reading the file segment fails, print an error and exit.
        if (!input)
        {
            perror("Failed to read file segment");
            exit(EXIT_FAILURE);
        }

        // Calculate the SHA256 hash for the read data segment.
        calculate_sha256(input, chunks_array[index_in_chunks_array]->size, output);

        free(input);

        // Copy the computed hash into the node's structure.
        strncpy(node->computed_hash, output, SHA256_HEXLEN);
        node->computed_hash[SHA256_HEXLEN] = '\0';

        // Set the validity of the node based on hash comparison.
        node->is_valid = (strcmp(node->expected_hash, node->computed_hash) == 0);
    }
    else
    {
        // Recursively initialize the left child of the current node.
        initialize_all_leaf_nodes(obj, node->left, hashs_array, chunks_array);

        // Recursively initialize the right child of the current node.
        initialize_all_leaf_nodes(obj, node->right, hashs_array, chunks_array);

        // For internal nodes, set the expected hash from the hashes array.
        strncpy(node->expected_hash, hashs_array[node->key - 1]->hash, SHA256_HEXLEN);
    }
}

// This function calculates the combined hash for a parent node in a Merkle tree.
// It combines the hashes of its child nodes, computes a new hash from them,
// and compares it with the expected hash to validate the node's integrity.
//
// Parameters:
//   - arg: A void pointer that should actually point to a struct merkle_tree_node.
//          This pointer is cast to the correct type within the function.
void calculate_parent_hashes(void *arg)
{
    // Cast the void pointer back to the appropriate type.
    struct merkle_tree_node *node = (struct merkle_tree_node *)arg;

    if (node->left)
    {
        // Buffer to store the combined hash of left and right children.
        char combined_hash[2 * SHA256_HEXLEN + 1] = {0};

        // Start by copying the left child's hash into the combined buffer.
        strncpy(combined_hash, node->left->computed_hash, SHA256_HEXLEN);

        // If there is a right child, append its hash to the combined buffer.
        if (node->right)
        {
            strncat(combined_hash, node->right->computed_hash, SHA256_HEXLEN);
        }

        // Compute the hash of the combined hashes to update the parent's computed hash.
        calculate_sha256(combined_hash, strlen(combined_hash), node->computed_hash);

        // Compare the computed hash with the expected hash to set the node's validity.
        node->is_valid = (strcmp(node->expected_hash, node->computed_hash) == 0);
    }



     // Signal that this node's hash has been calculated
    pthread_mutex_lock(&node->tree_lock);
    pthread_cond_signal(&node->tree_cond);
    pthread_mutex_unlock(&node->tree_lock);
}

// This function recursively adds tasks to a thread pool to calculate the hashes
// for all non-leaf nodes in a Merkle tree, starting from the leaves upwards.
//
// Parameters:
//   - pool: Pointer to the thread pool where tasks will be added.
//   - node: Pointer to the current node in the Merkle tree being processed.
void add_parent_hash_tasks(thread_pool_t *pool, struct merkle_tree_node *node)
{
    // Only proceed if the node is not NULL and not a leaf.
    if (node == NULL || node->is_leaf)
        return;

    // Recursively schedule hash tasks for the left and right children first.
    add_parent_hash_tasks(pool, node->left);
    add_parent_hash_tasks(pool, node->right);


 char zero_hash[SHA256_HEXLEN + 1] = {0};


      // Wait for the left child to be done
    if (node->is_leaf != 1 && memcmp(node->left->computed_hash, zero_hash, SHA256_HEXLEN + 1) == 0)
    {
        pthread_mutex_lock(&node->left->tree_lock);
        pthread_cond_wait(&node->left->tree_cond, &node->left->tree_lock);
        pthread_mutex_unlock(&node->left->tree_lock);
    }

    // Wait for the right child to be done
    if (node->is_leaf != 1 && memcmp(node->right->computed_hash, zero_hash, SHA256_HEXLEN + 1) == 0)
    {
        pthread_mutex_lock(&node->right->tree_lock);
        pthread_cond_wait(&node->right->tree_cond, &node->right->tree_lock);
        pthread_mutex_unlock(&node->right->tree_lock);
    }

    // Add the current node to the thread pool for hash calculation.
    thread_pool_add_task(pool, calculate_parent_hashes, (void *)node);
}

// This function builds a Merkle tree in parallel using multi-threading.
// It initializes and constructs the tree structure, computes hashes for all nodes,
// and ensures all parallel tasks are completed before returning the tree's root node.
//
// Parameters:
//   - obj: A pointer to a Bpkg_obj structure containing details about the tree and data.
//
// Returns:
//   - A pointer to the root node of the constructed Merkle tree, or NULL if an error occurs.
struct merkle_tree_node *build_merkle_tree_parallel(Bpkg_obj *obj,thread_pool_t *pool)
{
    // Check if the input object is valid and the tree height is greater than zero.
    if (!obj || obj->tree_height < 1)
        return NULL;

    int height = obj->tree_height; // The height of the Merkle tree.

    struct merkle_tree tree;

    // Convert linked list of hashes and chunks to arrays for easier access in parallel processing.
    Hashs **hashs_array = hash_list_to_array(obj->hashs);
    Chunk **chunks_array = chunk_list_to_array(obj->chunks);

    // Initialize the Merkle tree structure.
    create_merkle_tree(&tree, height);

    // Initialize all leaf nodes of the tree with respective hashes from the chunks array.
    initialize_all_leaf_nodes(obj, tree.root, hashs_array, chunks_array);

 
    // Add tasks to the thread pool to compute hashes for parent nodes starting from the leaves.
    add_parent_hash_tasks(pool, tree.root);

    // Lock the mutex and wait until all tasks are completed.
    pthread_mutex_lock(&pool->another_lock);
    while (pool->tasks_in_progress > 0)
    {
        pthread_cond_wait(&pool->notify, &pool->another_lock);
    }
    pthread_mutex_unlock(&pool->another_lock);

    // Assign unique keys to each node in the Merkle tree.
    assign_keys_to_merkle_tree(tree.root, 1);


    free(hashs_array);
    free(chunks_array);

    // Return the root of the Merkle tree.
    return tree.root;
}


