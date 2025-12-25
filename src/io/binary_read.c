#include <stdio.h>
#include <stdlib.h>

#include "../../include/io/binary_read.h"
#include "../../include/crypt/sha256.h"

char *read_file_segment(const char *filename, long offset, size_t size)
{
    FILE *file = fopen(filename, "rb"); // Open the file in binary read mode
  //  printf("%s\n",filename);
    if (file == NULL)
    {
        perror("Failed to open file");
        return NULL;
    }

    // Move to the specified offset in the file
    if (fseek(file, offset, SEEK_SET) != 0)
    {
        perror("Failed to seek to position");
        fclose(file);
        return NULL;
    }

    // Allocate memory for the data to be read
    char *buffer = malloc(size);
    if (buffer == NULL)
    {
        perror("Failed to allocate memory");
        fclose(file);
        return NULL;
    }

    // Read the data
    size_t bytesRead = fread(buffer, 1, size, file);
    if (bytesRead < size)
    {
        if (feof(file))
        {
            printf("End of file reached after reading %zu bytes.\n", bytesRead);
        }
        else
        {
            perror("Failed to read the full segment");
        }
        free(buffer);
        fclose(file);
        return NULL;
    }

  

    fclose(file);
    return buffer;
}


