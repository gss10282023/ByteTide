#ifndef SERVER_H
#define SERVER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include "../struct/peer.h"
#include "../struct/config.h"

#define SERVER_PORT 9000
#define MAX_PEER 2048

int make_socket_non_blocking(int sfd);
int create_and_bind(Config *config);
void handle_new_connection(int server_fd, int epoll_fd, Peer_node ** peer_list);

#endif // SERVER_H
