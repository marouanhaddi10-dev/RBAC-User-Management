#ifndef RBAC_ROLE_INDEX_H
#define RBAC_ROLE_INDEX_H

#include "common.h"

typedef struct Role Role;

typedef struct RoleIndexNode {
    int key;
    Role *role;
    struct RoleIndexNode *left;
    struct RoleIndexNode *right;
} RoleIndexNode;

typedef struct {
    RoleIndexNode *root;
    int size;
} RoleIndex;



void index_init(RoleIndex *index);
void index_clear(RoleIndex *index);

Role *index_find(const RoleIndex *index, int key, int *comparisons);

RbStatus index_insert(RoleIndex *index, int key, Role *role);

RbStatus index_remove(RoleIndex *index, int key);

int index_height(const RoleIndex *index);



#endif
