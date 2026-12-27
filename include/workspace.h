#ifndef RBAC_WORKSPACE_H
#define RBAC_WORKSPACE_H

#include "role_tree.h"

typedef struct Assignment {
    Role *role;
    struct Assignment *next;
} Assignment;

typedef struct User {
    int id;
    char name[RB_NAME_MAX + 1];
    Assignment *assignments;
    struct User *next;
} User;

typedef struct Item {
    int id;
    char name[RB_NAME_MAX + 1];
    struct Item *next;
} Item;

typedef struct Request {
    int id;
    int userId;
    int resourceId;
    int actionId;
    struct Request *next;
} Request;

typedef struct Workspace Workspace;

RbStatus workspace_create(int rootId, const char *rootName, Workspace **out);
RbStatus workspace_create_from_tree(RoleTree *tree, Workspace **out);
void workspace_destroy(Workspace *ws);

RoleTree *workspace_roles(const Workspace *ws);
RbStatus workspace_delete_role(Workspace *ws, int roleId);
int workspace_count_role_users(const Workspace *ws, const Role *role);

const User *workspace_users(const Workspace *ws);
const User *workspace_find_user(const Workspace *ws, int id);
int workspace_user_count(const Workspace *ws);
RbStatus workspace_add_user(Workspace *ws, int id, const char *name);
RbStatus workspace_rename_user(Workspace *ws, int id, const char *name);
RbStatus workspace_delete_user(Workspace *ws, int id);
RbStatus workspace_assign(Workspace *ws, int userId, int roleId);
RbStatus workspace_unassign(Workspace *ws, int userId, int roleId);

const Item *workspace_resources(const Workspace *ws);
const Item *workspace_find_resource(const Workspace *ws, int id);
RbStatus workspace_add_resource(Workspace *ws, int id, const char *name);
RbStatus workspace_rename_resource(Workspace *ws, int id, const char *name);
RbStatus workspace_delete_resource(Workspace *ws, int id);

const Item *workspace_actions(const Workspace *ws);
const Item *workspace_find_action(const Workspace *ws, int id);
RbStatus workspace_add_action(Workspace *ws, int id, const char *name);
RbStatus workspace_rename_action(Workspace *ws, int id, const char *name);
RbStatus workspace_delete_action(Workspace *ws, int id);

RbStatus workspace_grant(Workspace *ws, int roleId, int resourceId, int actionId);
RbStatus workspace_revoke(Workspace *ws, int roleId, int resourceId, int actionId);

const Request *workspace_requests(const Workspace *ws);
int workspace_request_count(const Workspace *ws);
RbStatus workspace_add_request(Workspace *ws, int id, int userId, int resourceId, int actionId);
RbStatus workspace_delete_request(Workspace *ws, int id);
int workspace_next_request_id(const Workspace *ws);

#endif
