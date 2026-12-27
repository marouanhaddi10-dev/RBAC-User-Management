#ifndef RBAC_COMMON_H
#define RBAC_COMMON_H

#include <stdbool.h>
#include <stddef.h>

enum {
    RB_NAME_MAX = 80,
    RB_MAX_ROLES = 5000,
    RB_MAX_USERS = 10000,
    RB_MAX_CATALOG = 1000,
    RB_MAX_REQUESTS = 20000
};

typedef enum {
    RB_OK = 0,
    RB_ERR_MEMORY,
    RB_ERR_LIMIT,
    RB_ERR_INVALID_ID,
    RB_ERR_INVALID_NAME,
    RB_ERR_DUPLICATE_ID,
    RB_ERR_UNKNOWN_ROLE,
    RB_ERR_UNKNOWN_PARENT,
    RB_ERR_SELF_PARENT,
    RB_ERR_CYCLE,
    RB_ERR_ROOT_PROTECTED,
    RB_ERR_MULTIPLE_ROOTS,
    RB_ERR_NO_ROOT,
    RB_ERR_DUPLICATE_ORDER,
    RB_ERR_HAS_CHILDREN,
    RB_ERR_HAS_USERS,
    RB_ERR_UNKNOWN_USER,
    RB_ERR_UNKNOWN_RESOURCE,
    RB_ERR_UNKNOWN_ACTION,
    RB_ERR_UNKNOWN_REQUEST,
    RB_ERR_DUPLICATE_ASSIGNMENT,
    RB_ERR_NOT_ASSIGNED,
    RB_ERR_DUPLICATE_GRANT,
    RB_ERR_NOT_GRANTED,
    RB_ERR_IN_USE,
    RB_ERR_EMPTY,
    RB_ERR_FORMAT,
    RB_ERR_IO
} RbStatus;

const char *status_message(RbStatus status);

bool name_is_valid(const char *name);

void name_copy(char target[RB_NAME_MAX + 1], const char *source);

void *rb_malloc(size_t size);
void rb_free(void *block);

#endif
