#ifndef RBAC_ROLE_TREE_INTERNAL_H
#define RBAC_ROLE_TREE_INTERNAL_H

#include "role_tree.h"

struct Role {
    int id;
    char name[RB_NAME_MAX + 1];
    struct Role *parent;
    struct Role *firstChild;
    struct Role *lastChild;
    struct Role *prevSibling;
    struct Role *nextSibling;
    Permission *permissions;
};

struct RoleTree {
    Role *root;
    RoleIndex index;
};

#endif
