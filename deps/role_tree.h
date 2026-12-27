#ifndef RBAC_ROLE_TREE_H
#define RBAC_ROLE_TREE_H

#include "common.h"
#include "role_index.h"

typedef struct RoleTree RoleTree;

typedef struct Permission {
    int resourceId;
    int actionId;
    struct Permission *next;
} Permission;

typedef struct RoleSpec {
    int id;
    char name[RB_NAME_MAX + 1];
    bool isRoot;
    int parentId;
    int siblingOrder;
    int line;
    struct RoleSpec *next;
} RoleSpec;

typedef enum { GRANT_NONE, GRANT_DIRECT, GRANT_INHERITED, GRANT_BOTH } GrantState;



RbStatus role_tree_create(int rootId, const char *rootName, RoleTree **out);
RbStatus role_tree_build(const RoleSpec *specs, RoleTree **out, const RoleSpec **badSpec);
void role_tree_destroy(RoleTree *tree);

Role *role_tree_root(const RoleTree *tree);
int role_tree_size(const RoleTree *tree);
const RoleIndex *role_tree_index(const RoleTree *tree);
Role *role_tree_find(const RoleTree *tree, int id);

int role_id(const Role *role);
const char *role_name(const Role *role);
Role *role_parent(const Role *role);
Role *role_first_child(const Role *role);
Role *role_next_sibling(const Role *role);
int role_depth(const Role *role);
int role_degree(const Role *role);
int role_height(const Role *role);
bool role_is_ancestor_or_self(const Role *candidate, const Role *role);

RbStatus role_tree_add(RoleTree *tree, int id, const char *name, int parentId);
RbStatus role_tree_rename(RoleTree *tree, int id, const char *name);
RbStatus role_tree_move(RoleTree *tree, int id, int newParentId);
RbStatus role_tree_delete_leaf(RoleTree *tree, int id);

int role_dfs(const Role *start);

const Permission *role_permissions(const Role *role);
RbStatus role_add_permission(Role *role, int resourceId, int actionId);
RbStatus role_remove_permission(Role *role, int resourceId, int actionId);
bool role_grants(const Role *role, int resourceId, int actionId, long long *comparisons);
GrantState role_grant_state(const Role *role, int resourceId, int actionId, const Role **source);

bool role_tree_is_consistent(const RoleTree *tree);

#endif
