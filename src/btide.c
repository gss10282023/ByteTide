#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include <limits.h>

#include <unistd.h>
#include <fcntl.h>

#include "../include/common/btide_common.h"
#include "../include/btide_command/btide_command.h"
#include "../include/struct/config.h"

int main(int argc, char **argv)
{
    

    if (argc != 2)
    {
        fprintf(stderr, "Usage: %s <config_file>\n", argv[0]);
        return 1;
    }

    if (strlen(argv[1]) > NAME_MAX)
    {

        return 1;
    }

    run_program(argv[1]);

    return 0;
}


