#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>
#include "../../include/struct/peer.h"

// Create a new node
Peer_node *create_peer_node(int fd, struct sockaddr_in addr)
{
    Peer_node *new_node = (Peer_node *)malloc(sizeof(Peer_node));
    if (new_node == NULL)
    {
        perror("Memory allocation failed");
        exit(EXIT_FAILURE);
    }
    new_node->fd = fd;
    new_node->addr = addr;
    new_node->waiting_for_ack = 0;
    new_node->waiting_for_acp = 0;
    new_node->waiting_for_pog = 0;
    new_node->waiting_for_res = 0;
    new_node->ping_time = 0;
    new_node->connection_time = time(NULL);
    new_node->next = NULL;
    return new_node;
}

// Append a node to the end of the list
void append_peer_list(Peer_node **head, Peer_node *new_node)
{
    // Ensure new_node's next is NULL
    new_node->next = NULL;

    if (*head == NULL)
    {
        *head = new_node;
    }
    else
    {
        Peer_node *current = *head;
        while (current->next != NULL)
        {
            current = current->next;
        }
        current->next = new_node;
    }
}

Peer_node *find_peer_node(Peer_node *head, const char *address, const char *port)
{
    if (head == NULL || address == NULL || port == NULL)
    {
        return NULL;
    }

    struct sockaddr_in target_addr;
    memset(&target_addr, 0, sizeof(target_addr));
    target_addr.sin_family = AF_INET;

    if (inet_pton(AF_INET, address, &target_addr.sin_addr) <= 0)
    {
        perror("Invalid address");
        return NULL;
    }

    int target_port = atoi(port);
    target_addr.sin_port = htons(target_port);

    Peer_node *current = head;
    while (current != NULL)
    {
        if (current->addr.sin_addr.s_addr == target_addr.sin_addr.s_addr &&
            current->addr.sin_port == target_addr.sin_port)
        {
            return current;
        }
        current = current->next;
    }

    return NULL;
}
Peer_node *find_peer_by_fd(Peer_node *head, int fd)
{
    if (head == NULL)
    {
        return NULL;
    }

    Peer_node *current = head;
    while (current != NULL)
    {
        if (current->fd == fd)
        {
            return current;
        }
        current = current->next;
    }

    return NULL;
}

void remove_peer_node(Peer_node **head, Peer_node *node_to_remove)
{
    if (head == NULL || *head == NULL || node_to_remove == NULL)
    {
        return;
    }

    Peer_node *current = *head;
    Peer_node *previous = NULL;

    while (current != NULL)
    {
        if (current == node_to_remove)
        {
            if (previous == NULL) // Node to remove is the head
            {
                *head = current->next;
            }
            else
            {
                previous->next = current->next;
            }
            free(current);
            current = NULL;
            return;
        }
        previous = current;
        current = current->next;
    }
}

// void print_peer_list(Peer_node *head)
// {
//     if (head == NULL)
//     {
//         printf("Not connected to any peers.\n");
//         return; // If there are no nodes after head, print message
//     }
//     // peer_node *current = head->next; // Start from the second node
//     Peer_node *current = head;
//     int count = 1; // Initialize count for the nodes starting from 1
//     printf("Connected to:\n");
//     while (current != NULL)
//     {
//         printf("%d. %s:%d\n", count, inet_ntoa(current->addr.sin_addr), ntohs(current->addr.sin_port));
//         current = current->next; // Move to the next node
//         count++;                 // Increment count for the next node
//     }
// }

void print_peer_list(Peer_node *head)
{
    // if (head == NULL)
    // {
    //     printf("Not connected to any peers.\n");
    //     return; // If there are no nodes after head, print message
    // }

    Peer_node *current = head;
    int count = 1;        // Initialize count for the nodes starting from 1
    int should_print = 0; // Flag to check if we should print "Connected to:"

    // First pass to check if there is any node that should be printed
    while (current != NULL)
    {
        if (current->waiting_for_acp != 1 && current->waiting_for_ack != 1 &&
            current->waiting_for_res != 1 && current->waiting_for_pog != 1)
        {
            should_print = 1;
            break;
        }
        current = current->next;
    }

    if (!should_print)
    {
        printf("Not connected to any peers\n");
        return;
    }

    // Reset current to head for second pass to print nodes
    current = head;
    printf("Connected to:\n");
     printf("\n");
    while (current != NULL)
    {
        if (current->waiting_for_acp != 1 && current->waiting_for_ack != 1 &&
            current->waiting_for_res != 1 && current->waiting_for_pog != 1)
        {
            printf("%d. %s:%d\n", count, inet_ntoa(current->addr.sin_addr), ntohs(current->addr.sin_port));
            count++; // Increment count for the next node
        }
        current = current->next; // Move to the next node
    }
}
// // Function to print the details of a peer node
// void print_peer_list(Peer_node *head) {
//     Peer_node *current = head;
//     while (current != NULL) {
//         printf("File Descriptor: %d\n", current->fd);
//         printf("Address: %s\n", inet_ntoa(current->addr.sin_addr));
//         printf("Port: %d\n", ntohs(current->addr.sin_port));
//         printf("Waiting for ACP: %d\n", current->waiting_for_acp);
//         printf("Waiting for ACK: %d\n", current->waiting_for_ack);
//         printf("Waiting for RES: %d\n", current->waiting_for_res);
//         printf("Waiting for POG: %d\n", current->waiting_for_pog);

//         char conn_time_str[26];
//         char ping_time_str[26];
//         ctime_r(&current->connection_time, conn_time_str);
//         ctime_r(&current->ping_time, ping_time_str);

//         // Remove newline characters added by ctime_r
//         conn_time_str[strcspn(conn_time_str, "\n")] = 0;
//         ping_time_str[strcspn(ping_time_str, "\n")] = 0;

//         printf("Connection Time: %s\n", conn_time_str);
//         printf("Ping Time: %s\n", ping_time_str);
//         printf("-----------------------------\n");
//         current = current->next;
//     }
// }

// Free list memory
void free_peer_list(Peer_node *head)
{
    Peer_node *current = head;
    while (current != NULL)
    {
        Peer_node *next = current->next;
        free(current);
        current = next;
    }
}
