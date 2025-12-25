#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

#include "../include/struct/config.h"
#include "../include/struct/bpkg.h"

void parse_config(const char *filename, Config *config)
{
    FILE *file = fopen(filename, "r");
    if (!file)
    {
        perror("Error opening configuration file");
        exit(3);
    }

    char line[MAX_LINE_LENGTH];
    int line_number = 0;

    while (fgets(line, sizeof(line), file))
    {
        if (line[strlen(line) - 1] != '\n' && !feof(file))
        {
     //       fprintf(stderr, "Line in configuration file exceeds maximum length: %s\n", line);
            exit(3);
        }

        char *token = strtok(line, ":");
        if (!token)
        {
     //       fprintf(stderr, "Invalid configuration line: %s\n", line);
            exit(3);
        }

        line_number++;

        switch (line_number)
        {
        case 1:
            if (strcmp(token, "directory") != 0)
            {
       //         fprintf(stderr, "Expected 'directory' on line 1, found: %s\n", token);
                exit(3);
            }
            token = strtok(NULL, " \n");
            if (!token)
            {
       //         fprintf(stderr, "Invalid directory configuration\n");
                exit(3);
            }
            if (strlen(token) > PATH_MAX)
            {
       //         fprintf(stderr, "Directory path exceeds the maximum allowed length of %d characters.\n", PATH_MAX);
                exit(3);
            }
            strncpy(config->directory, token, sizeof(config->directory) - 1);
            config->directory[sizeof(config->directory) - 1] = '\0';
            break;

        case 2:
            if (strcmp(token, "max_peers") != 0)
            {
       //         fprintf(stderr, "Expected 'max_peers' on line 2, found: %s\n", token);
                exit(EXIT_FAILURE);
            }
            token = strtok(NULL, " \n");
            if (!token)
            {
       //         fprintf(stderr, "Invalid max_peers configuration\n");
                exit(EXIT_FAILURE);
            }
            char *endptr;
            long max_peers = strtol(token, &endptr, 10);
            if (*endptr != '\0' || max_peers < 1 || max_peers > 2048)
            {
         //       fprintf(stderr, "Invalid max_peers value\n");
                exit(EXIT_CODE_PEERS);
            }
            config->max_peers = (int)max_peers;
            break;

        case 3:
            if (strcmp(token, "port") != 0)
            {
    //            fprintf(stderr, "Expected 'port' on line 3, found: %s\n", token);
                exit(EXIT_FAILURE);
            }
            token = strtok(NULL, " \n");
            if (!token)
            {
        //        fprintf(stderr, "Invalid port configuration\n");
                exit(EXIT_FAILURE);
            }
            long port_value = strtol(token, &endptr, 10);
            if (*endptr != '\0' || port_value <= MAX_IDENT || port_value > 65535)
            {
       //         fprintf(stderr, "Invalid port value\n");
                exit(EXIT_CODE_PORT);
            }
            config->port = (uint16_t)port_value;
            break;

        default:
            fprintf(stderr, "Unexpected extra line in configuration file: %s\n", line);
            exit(EXIT_FAILURE);
        }
    }

    fclose(file);

    if (line_number != 3)
    {
        fprintf(stderr, "Configuration file should contain exactly 3 lines\n");
        exit(EXIT_FAILURE);
    }
}

void create_directory(const char *path)
{
    struct stat st = {0};

    if (stat(path, &st) == -1)
    {
        if (mkdir(path, 0700) == -1)
        {
           perror("Error creating directory");
            exit(EXIT_CODE_DIR);
        }
    }
    else if (!S_ISDIR(st.st_mode))
    {
      //  fprintf(stderr, "Path exists and is not a directory\n");
        exit(EXIT_CODE_DIR);
    }
}

void set_filename_with_directory(Bpkg_obj *bpkg_obj, Config *config) {
    if (bpkg_obj == NULL || config == NULL) {
        return;
    }

    size_t directory_len = strlen(config->directory);
    size_t filename_len = strlen(bpkg_obj->filename);
    size_t total_len = directory_len + filename_len + 2; // 1 for '/' or '\0'

    if (total_len > PATH_MAX) {
     //   fprintf(stderr, "Error: Combined path length exceeds the maximum allowed limit\n");
        exit(EXIT_FAILURE);
    }

    char *full_path = (char *)malloc(total_len);
    if (!full_path) {
   //     perror("Error allocating memory for full path");
        exit(EXIT_FAILURE);
    }

    strcpy(full_path, config->directory);
    if (config->directory[directory_len - 1] != '/') {
        strcat(full_path, "/");
    }
    strcat(full_path, bpkg_obj->filename);

    // Check if the file exists, if not, create it with the specified size
    create_file_if_not_exists(full_path, bpkg_obj->size);

    free(bpkg_obj->filename); // Free the old filename if it was dynamically allocated
    bpkg_obj->filename = full_path;
}

void create_file_if_not_exists(const char *path, size_t size) {
    int fd = open(path, O_RDWR | O_CREAT | O_EXCL, S_IRUSR | S_IWUSR);
    if (fd == -1) {
        // File already exists or error
        return;
    }

    if (ftruncate(fd, size) == -1) {
        perror("Error setting file size");
        close(fd);
        exit(EXIT_FAILURE);
    }

    close(fd);
}