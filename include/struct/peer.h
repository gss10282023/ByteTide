
#ifndef PEER_H
#define PEER_H



#include <netinet/in.h>
#include <time.h>


#define TIMEOUT 3 //Set timeout 3 seconds 


// Define the structure for a peer node
typedef struct peer_node {
    int fd;                     // File descriptor for the peer connection
    struct sockaddr_in addr;    // Address structure for the peer
    int waiting_for_acp;
    int waiting_for_ack;
    int waiting_for_res;
    int waiting_for_pog;
    time_t connection_time; // Record established time
    time_t ping_time; // Record time of sent PNG packet
    struct peer_node *next;     // Pointer to the next node in the list
} Peer_node;

// Function declarations
Peer_node* create_peer_node(int fd, struct sockaddr_in addr);
void append_peer_list(Peer_node **head, Peer_node *new_node);
void print_peer_list(Peer_node *head);
void free_peer_list(Peer_node *head);



Peer_node *find_peer_node(Peer_node *head, const char *address, const char *port);
Peer_node *find_peer_by_fd(Peer_node *head, int fd);
void remove_peer_node(Peer_node **head, Peer_node *node_to_remove);

#endif // PEER_H
