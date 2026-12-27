#include "common.h"

#include <stdlib.h>

void *rb_malloc(size_t size)
{
    return malloc(size);
}
void rb_free(void *block)
{
    free(block);
}
