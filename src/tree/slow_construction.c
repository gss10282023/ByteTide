#include "../../include/tree/slow_construction.h"

// Function to create a new merkle tree node
struct merkle_tree_node *create_merkle_tree_node(int is_leaf, const char *expected_hash)
{
    struct merkle_tree_node *node = (struct merkle_tree_node *)malloc(sizeof(struct merkle_tree_node));
    if (!node)
    {
        perror("Failed to allocate memory for merkle tree node");
        exit(EXIT_FAILURE);
    }

    memset(node, 0, sizeof(struct merkle_tree_node));
    node->left = NULL;
    node->right = NULL;
    node->is_leaf = is_leaf;

    pthread_mutex_init(&node->tree_lock, NULL);
    pthread_cond_init(&node->tree_cond, NULL);

    // Copy the expected hash value into the node
    strncpy(node->expected_hash, expected_hash, SHA256_HEXLEN);
    node->expected_hash[SHA256_HEXLEN] = '\0';
    return node;
}

// Function to initialize leaf nodes
struct merkle_tree_node **initialize_leaf_nodes(Bpkg_obj *obj)
{
    if (!obj)
        return NULL;

    Chunk *chunk = obj->chunks;
    struct merkle_tree_node **leaf_nodes = (struct merkle_tree_node **)malloc(obj->nchunks * sizeof(struct merkle_tree_node *));
    if (!leaf_nodes)
    {
        perror("Failed to allocate memory for leaf nodes");
        exit(EXIT_FAILURE);
    }
    int index = 0;
    while (chunk)
    {
        struct merkle_tree_node *leaf = create_merkle_tree_node(1, chunk->hash);
        if (!leaf)
        {
            perror("Failed to create leaf node");
            free(leaf_nodes);
            exit(EXIT_FAILURE);
        }
        char output[SHA256_CHUNK_SZ + 1] = {0};

        // Read the file segment corresponding to the chunk
        char *input = read_file_segment(obj->filename, chunk->offset, chunk->size);
        if (!input)
        {
            perror("Failed to read file segment");
            free(leaf);
            free(leaf_nodes);
            exit(EXIT_FAILURE);
        }
        // Compute the SHA256 hash of the file segment
        calculate_sha256(input, chunk->size, output);

        free(input);

        // Store the computed hash in the leaf node
        strncpy(leaf->computed_hash, output, SHA256_HEXLEN);
        leaf->computed_hash[SHA256_HEXLEN] = '\0';

        leaf->is_valid = (strcmp(leaf->expected_hash, leaf->computed_hash) == 0);
        leaf->level = obj->tree_height;
        leaf_nodes[index++] = leaf;

        chunk = chunk->next;
    }
    return leaf_nodes;
}

// Function to build the merkle tree and compute hashes
struct merkle_tree_node *build_merkle_tree(Bpkg_obj *obj)
{
    if (!obj || obj->nchunks == 0)
        return NULL;
  
    struct merkle_tree_node **leaf_nodes = initialize_leaf_nodes(obj);
    if (!leaf_nodes)
        return NULL;

    int num_nodes = obj->nchunks;
    int current_height = obj->tree_height;

    struct merkle_tree_node **current_level = leaf_nodes;
    Hashs **hashs_array = hash_list_to_array(obj->hashs);

    // Build the tree by iteratively combining nodes
    while (num_nodes > 1)
    {
        int parent_index = 0;
        int num_parents = num_nodes / 2;

        struct merkle_tree_node **parent_level = (struct merkle_tree_node **)malloc(num_parents * sizeof(struct merkle_tree_node *));
        if (!parent_level)
        {
            perror("Failed to allocate memory for parent nodes");
            while (--num_nodes >= 0)
                free(current_level[num_nodes]);
            free(current_level);
            free(hashs_array);
            exit(EXIT_FAILURE);
        }

        --current_height;
        int parent_start_hash_list_index = 1 << (current_height - 1);
        parent_start_hash_list_index = parent_start_hash_list_index - 1; // Hashs list's start index is 0

        for (int i = 0; i < num_nodes; i += 2)
        {
            struct merkle_tree_node *left = current_level[i];
            struct merkle_tree_node *right = (i + 1 < num_nodes) ? current_level[i + 1] : NULL;

            char *parent_expected_hash = hashs_array[parent_start_hash_list_index]->hash;

            struct merkle_tree_node *parent = create_merkle_tree_node(0, parent_expected_hash);
            if (!parent)
            {
                perror("Failed to create parent node");
                free(parent_level);
                while (--num_nodes >= 0)
                    free(current_level[num_nodes]);
                free(current_level);
                free(hashs_array);
                return NULL;
            }

            parent->level = current_height;
            parent->left = left;
            parent->right = right;

            char combined_hash[2 * SHA256_HEXLEN + 1] = {0};

            strncpy(combined_hash, left->computed_hash, SHA256_HEXLEN);
            if (right)
            {
                strncat(combined_hash, right->computed_hash, SHA256_HEXLEN);
            }

            // Compute the hash of the combined left and right node hashes
            calculate_sha256(combined_hash, strlen(combined_hash), parent->computed_hash);

            parent->is_valid = (strcmp(parent->expected_hash, parent->computed_hash) == 0);

            parent_start_hash_list_index++;

            parent_level[parent_index++] = parent;
        }
        free(current_level);
        current_level = parent_level;
        num_nodes = num_parents;
    }

    struct merkle_tree_node *root = current_level[0];
    assign_keys_to_merkle_tree(root, 1);
    free(hashs_array);
    free(current_level);
    return root;
}




