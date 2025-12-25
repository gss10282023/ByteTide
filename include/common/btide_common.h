#ifndef BTIDE_COMMON_H
#define BTIDE_COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include <limits.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>

#include "../btide_command/btide_command.h"
#include "../utils/btide_command_utils.h"
#include "../struct/bpkg_list.h"
#include "../struct/peer.h"
#include "../network/epoll.h"
#include "../network/packet.h"
#include "../network/server.h"


#endif // BTIDE_COMMON_H
