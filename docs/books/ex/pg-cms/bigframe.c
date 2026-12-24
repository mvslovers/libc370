#include <stdlib.h>
#include <string.h>

/* A local array larger than the guard zone: the frame is 16 KB. */
int work_stack(void)
{
    char buffer[16384];

    /* One store, at the far end of the array. A loop that filled the
       array from its first byte on would reach the guard zone first. */
    buffer[sizeof buffer - 1] = 1;
    return buffer[sizeof buffer - 1];
}

/* The same work with the 16 KB from the heap. */
int work_heap(void)
{
    char *buffer = malloc(16384);
    int rc;

    if (buffer == NULL) {
        return -1;
    }
    memset(buffer, 0, 16384);
    buffer[16384 - 1] = 1;
    rc = buffer[0];
    free(buffer);
    return rc;
}
