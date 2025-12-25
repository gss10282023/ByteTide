#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>

#include "../struct/bpkg_list.h"
#include "../struct/config.h"
#include "../struct/peer.h"
#include "../network/packet.h"

#define MAX_DATA 2998

void connect_peer(Peer_node **head, const char *address, const char *port, int epoll_fd);

void disconnect_peer(Peer_node **head, const char *address, const char *port);
void add_package(const char *path, Bpkg_List *list, Config config);
void check_for_timeouts(Peer_node **peer_list);
void list_packages( Bpkg_List *list);
void send_png_to_peers(Peer_node *peer_list);
void remove_package(Bpkg_List *list, char *ident);
void fetch_chunk(const char *ip, const char *port_str, Bpkg_obj *bpkg_obj, Chunk *chunk, Peer_node **peer_list);
void handle_req_packet(Peer_node *peer, const struct btide_packet *req_pkt, Bpkg_List *bpkg_list, Peer_node **peer_list);
void handle_res_packet(const struct btide_packet *res_pkt, Bpkg_List *bpkg_list);

int is_fd_open(int fd);
int is_valid_ip(const char *ip);
int is_valid_port(const char *port);