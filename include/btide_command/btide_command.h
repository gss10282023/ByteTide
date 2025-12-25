#include <stdio.h>
#include <stdlib.h>
#include "../struct/config.h"
#include "../phread/phread_pool.h"
#include "../struct/bpkg_list.h"
#include "../struct/peer.h"
#include "../utils/preprocess_utils.h"
#include "../struct/bpkg.h"
#define MAX_WAIT_TIME 10000
#define TEMPORY_READ_LINE 512
#define MAX_EPOLL_TIME 1000
#define IDENT_LENGTH 1024
#define HASH_LENGTH 64
extern int count;
int get_cpu_cores();
void run_program(const char *config_file);
int handle_user_input(Config config, Bpkg_List *bpkg_list, Peer_node **peer_list, int epoll_fd);
void handle_peer_event(int fd, Peer_node **peer_list, Bpkg_List * bpkg_list);