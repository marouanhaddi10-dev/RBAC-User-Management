#include "workspace.h"

#include <limits.h>

typedef struct {
    Item *head;
    Item *tail;
    int count;
    int maxId;
} ItemList;

struct Workspace {
    RoleTree *roles;
    User *users;
    User *lastUser;
    int userCount;
    int maxUserId;
    ItemList resources;
    ItemList actions;
    Request *requests;
    Request *lastRequest;
    int requestCount;
    int maxRequestId;
};

static void items_init(ItemList *list)
{
    list->head = NULL;
    list->tail = NULL;
    list->count = 0;
    list->maxId = 0;
}

static void items_clear(ItemList *list)
{
    while (list->head != NULL) {
        Item *next = list->head->next;
        rb_free(list->head);
        list->head = next;
    }
    items_init(list);
}

static Item *items_find(const ItemList *list, int id)
{
    Item *current = list->head;
    while (current != NULL && current->id != id) {
        current = current->next;
    }
    return current;
}

static RbStatus items_add(ItemList *list, int id, const char *name)
{
    if (id <= 0) {
        return RB_ERR_INVALID_ID;
    }
    if (!name_is_valid(name)) {
        return RB_ERR_INVALID_NAME;
    }
    if (id <= list->maxId && items_find(list, id) != NULL) {
        return RB_ERR_DUPLICATE_ID;
    }
    if (list->count >= RB_MAX_CATALOG) {
        return RB_ERR_LIMIT;
    }
    Item *item = rb_malloc(sizeof *item);
    if (item == NULL) {
        return RB_ERR_MEMORY;
    }
    item->id = id;
    name_copy(item->name, name);
    item->next = NULL;
    if (list->tail == NULL) {
        list->head = item;
    } else {
        list->tail->next = item;
    }
    list->tail = item;
    list->count++;
    if (id > list->maxId) {
        list->maxId = id;
    }
    return RB_OK;
}

static RbStatus items_rename(ItemList *list, int id, const char *name, RbStatus unknown)
{
    Item *item = items_find(list, id);
    if (item == NULL) {
        return unknown;
    }
    if (!name_is_valid(name)) {
        return RB_ERR_INVALID_NAME;
    }
    name_copy(item->name, name);
    return RB_OK;
}

static void items_remove(ItemList *list, int id)
{
    Item *previous = NULL;
    Item *item = list->head;
    while (item->id != id) {
        previous = item;
        item = item->next;
    }
    if (previous == NULL) {
        list->head = item->next;
    } else {
        previous->next = item->next;
    }
    if (list->tail == item) {
        list->tail = previous;
    }
    list->count--;
    rb_free(item);
}

RbStatus workspace_create_from_tree(RoleTree *tree, Workspace **out)
{
    Workspace *ws = rb_malloc(sizeof *ws);
    if (ws == NULL) {
        return RB_ERR_MEMORY;
    }
    ws->roles = tree;
    ws->users = NULL;
    ws->lastUser = NULL;
    ws->userCount = 0;
    ws->maxUserId = 0;
    items_init(&ws->resources);
    items_init(&ws->actions);
    ws->requests = NULL;
    ws->lastRequest = NULL;
    ws->requestCount = 0;
    ws->maxRequestId = 0;
    *out = ws;
    return RB_OK;
}

RbStatus workspace_create(int rootId, const char *rootName, Workspace **out)
{
    RoleTree *tree = NULL;
    RbStatus status = role_tree_create(rootId, rootName, &tree);
    if (status != RB_OK) {
        return status;
    }
    status = workspace_create_from_tree(tree, out);
    if (status != RB_OK) {
        role_tree_destroy(tree);
    }
    return status;
}

static void free_user(User *user)
{
    while (user->assignments != NULL) {
        Assignment *next = user->assignments->next;
        rb_free(user->assignments);
        user->assignments = next;
    }
    rb_free(user);
}

void workspace_destroy(Workspace *ws)
{
    if (ws == NULL) {
        return;
    }
    while (ws->users != NULL) {
        User *next = ws->users->next;
        free_user(ws->users);
        ws->users = next;
    }
    while (ws->requests != NULL) {
        Request *next = ws->requests->next;
        rb_free(ws->requests);
        ws->requests = next;
    }
    items_clear(&ws->resources);
    items_clear(&ws->actions);
    role_tree_destroy(ws->roles);
    rb_free(ws);
}

RoleTree *workspace_roles(const Workspace *ws)
{
    return ws->roles;
}

int workspace_count_role_users(const Workspace *ws, const Role *role)
{
    int count = 0;
    for (const User *user = ws->users; user != NULL; user = user->next) {
        for (const Assignment *a = user->assignments; a != NULL; a = a->next) {
            if (a->role == role) {
                count++;
            }
        }
    }
    return count;
}

RbStatus workspace_delete_role(Workspace *ws, int roleId)
{
    const Role *role = role_tree_find(ws->roles, roleId);
    if (role == NULL) {
        return RB_ERR_UNKNOWN_ROLE;
    }
    if (role == role_tree_root(ws->roles)) {
        return RB_ERR_ROOT_PROTECTED;
    }
    if (role_first_child(role) != NULL) {
        return RB_ERR_HAS_CHILDREN;
    }
    if (workspace_count_role_users(ws, role) > 0) {
        return RB_ERR_HAS_USERS;
    }
    return role_tree_delete_leaf(ws->roles, roleId);
}

static User *find_user(const Workspace *ws, int id)
{
    User *current = ws->users;
    while (current != NULL && current->id != id) {
        current = current->next;
    }
    return current;
}

const User *workspace_users(const Workspace *ws)
{
    return ws->users;
}
const User *workspace_find_user(const Workspace *ws, int id)
{
    return find_user(ws, id);
}
int workspace_user_count(const Workspace *ws)
{
    return ws->userCount;
}

RbStatus workspace_add_user(Workspace *ws, int id, const char *name)
{
    if (id <= 0) {
        return RB_ERR_INVALID_ID;
    }
    if (!name_is_valid(name)) {
        return RB_ERR_INVALID_NAME;
    }
    if (id <= ws->maxUserId && find_user(ws, id) != NULL) {
        return RB_ERR_DUPLICATE_ID;
    }
    if (ws->userCount >= RB_MAX_USERS) {
        return RB_ERR_LIMIT;
    }
    User *user = rb_malloc(sizeof *user);
    if (user == NULL) {
        return RB_ERR_MEMORY;
    }
    user->id = id;
    name_copy(user->name, name);
    user->assignments = NULL;
    user->next = NULL;
    if (ws->lastUser == NULL) {
        ws->users = user;
    } else {
        ws->lastUser->next = user;
    }
    ws->lastUser = user;
    ws->userCount++;
    if (id > ws->maxUserId) {
        ws->maxUserId = id;
    }
    return RB_OK;
}

RbStatus workspace_rename_user(Workspace *ws, int id, const char *name)
{
    User *user = find_user(ws, id);
    if (user == NULL) {
        return RB_ERR_UNKNOWN_USER;
    }
    if (!name_is_valid(name)) {
        return RB_ERR_INVALID_NAME;
    }
    name_copy(user->name, name);
    return RB_OK;
}

RbStatus workspace_delete_user(Workspace *ws, int id)
{
    User *previous = NULL;
    User *user = ws->users;
    while (user != NULL && user->id != id) {
        previous = user;
        user = user->next;
    }
    if (user == NULL) {
        return RB_ERR_UNKNOWN_USER;
    }
    if (previous == NULL) {
        ws->users = user->next;
    } else {
        previous->next = user->next;
    }
    if (ws->lastUser == user) {
        ws->lastUser = previous;
    }
    ws->userCount--;
    free_user(user);
    return RB_OK;
}

RbStatus workspace_assign(Workspace *ws, int userId, int roleId)
{
    User *user = find_user(ws, userId);
    if (user == NULL) {
        return RB_ERR_UNKNOWN_USER;
    }
    Role *role = role_tree_find(ws->roles, roleId);
    if (role == NULL) {
        return RB_ERR_UNKNOWN_ROLE;
    }

    Assignment *current = user->assignments;
    Assignment *previous = NULL;
    while (current != NULL) {
        if (current->role == role) {
            return RB_ERR_DUPLICATE_ASSIGNMENT;
        }
        previous = current;
        current = current->next;
    }

    Assignment *newNode = rb_malloc(sizeof *newNode);
    if (newNode == NULL) {
        return RB_ERR_MEMORY;
    }
    newNode->role = role;
    newNode->next = NULL;

    if (previous == NULL) {
        user->assignments = newNode;
    } else {
        previous->next = newNode;
    }
    return RB_OK;
}

RbStatus workspace_unassign(Workspace *ws, int userId, int roleId)
{
    User *user = find_user(ws, userId);
    if (user == NULL) {
        return RB_ERR_UNKNOWN_USER;
    }
    const Role *role = role_tree_find(ws->roles, roleId);
    if (role == NULL) {
        return RB_ERR_UNKNOWN_ROLE;
    }

    Assignment *current = user->assignments;
    Assignment *previous = NULL;
    while (current != NULL) {
        if (current->role == role) {
            if (previous == NULL) {
                user->assignments = current->next;
            } else {
                previous->next = current->next;
            }
            rb_free(current);
            return RB_OK;
        }
        previous = current;
        current = current->next;
    }
    return RB_ERR_NOT_ASSIGNED;
}

typedef struct {
    int resourceId;
    int actionId;
    bool used;
} GrantSearch;

static void search_grants(const Role *role, GrantSearch *search)
{
    if (role == NULL) {
        return;
    }
    for (const Permission *p = role_permissions(role); p != NULL; p = p->next) {
        if ((search->resourceId == 0 || p->resourceId == search->resourceId)
            && (search->actionId == 0 || p->actionId == search->actionId)) {
            search->used = true;
        }
    }

    const Role *child = role_first_child(role);
    while (child != NULL) {
        search_grants(child, search);
        child = role_next_sibling(child);
    }
}

static bool grant_exists(const Workspace *ws, int resourceId, int actionId)
{
    GrantSearch search = { resourceId, actionId, false };
    search_grants(role_tree_root(ws->roles), &search);
    return search.used;
}

const Item *workspace_resources(const Workspace *ws)
{
    return ws->resources.head;
}
const Item *workspace_find_resource(const Workspace *ws, int id)
{
    return items_find(&ws->resources, id);
}

RbStatus workspace_add_resource(Workspace *ws, int id, const char *name)
{
    return items_add(&ws->resources, id, name);
}

RbStatus workspace_rename_resource(Workspace *ws, int id, const char *name)
{
    return items_rename(&ws->resources, id, name, RB_ERR_UNKNOWN_RESOURCE);
}

RbStatus workspace_delete_resource(Workspace *ws, int id)
{
    if (items_find(&ws->resources, id) == NULL) {
        return RB_ERR_UNKNOWN_RESOURCE;
    }
    if (grant_exists(ws, id, 0)) {
        return RB_ERR_IN_USE;
    }
    items_remove(&ws->resources, id);
    return RB_OK;
}

const Item *workspace_actions(const Workspace *ws)
{
    return ws->actions.head;
}
const Item *workspace_find_action(const Workspace *ws, int id)
{
    return items_find(&ws->actions, id);
}

RbStatus workspace_add_action(Workspace *ws, int id, const char *name)
{
    return items_add(&ws->actions, id, name);
}

RbStatus workspace_rename_action(Workspace *ws, int id, const char *name)
{
    return items_rename(&ws->actions, id, name, RB_ERR_UNKNOWN_ACTION);
}

RbStatus workspace_delete_action(Workspace *ws, int id)
{
    if (items_find(&ws->actions, id) == NULL) {
        return RB_ERR_UNKNOWN_ACTION;
    }
    if (grant_exists(ws, 0, id)) {
        return RB_ERR_IN_USE;
    }
    items_remove(&ws->actions, id);
    return RB_OK;
}

static RbStatus check_grant_ids(const Workspace *ws, const Role *role, int resourceId, int actionId)
{
    if (role == NULL) {
        return RB_ERR_UNKNOWN_ROLE;
    }
    if (items_find(&ws->resources, resourceId) == NULL) {
        return RB_ERR_UNKNOWN_RESOURCE;
    }
    if (items_find(&ws->actions, actionId) == NULL) {
        return RB_ERR_UNKNOWN_ACTION;
    }
    return RB_OK;
}

RbStatus workspace_grant(Workspace *ws, int roleId, int resourceId, int actionId)
{
    Role *role = role_tree_find(ws->roles, roleId);
    RbStatus status = check_grant_ids(ws, role, resourceId, actionId);
    if (status == RB_OK) {
        return role_add_permission(role, resourceId, actionId);
    }
    return status;
}

RbStatus workspace_revoke(Workspace *ws, int roleId, int resourceId, int actionId)
{
    Role *role = role_tree_find(ws->roles, roleId);
    RbStatus status = check_grant_ids(ws, role, resourceId, actionId);
    if (status == RB_OK) {
        return role_remove_permission(role, resourceId, actionId);
    }
    return status;
}

const Request *workspace_requests(const Workspace *ws)
{
    return ws->requests;
}
int workspace_request_count(const Workspace *ws)
{
    return ws->requestCount;
}

static const Request *find_request(const Workspace *ws, int id)
{
    const Request *current = ws->requests;
    while (current != NULL && current->id != id) {
        current = current->next;
    }
    return current;
}

RbStatus workspace_add_request(Workspace *ws, int id, int userId, int resourceId, int actionId)
{
    if (id <= 0 || userId <= 0 || resourceId <= 0 || actionId <= 0) {
        return RB_ERR_INVALID_ID;
    }
    if (id <= ws->maxRequestId && find_request(ws, id) != NULL) {
        return RB_ERR_DUPLICATE_ID;
    }
    if (ws->requestCount >= RB_MAX_REQUESTS) {
        return RB_ERR_LIMIT;
    }
    Request *request = rb_malloc(sizeof *request);
    if (request == NULL) {
        return RB_ERR_MEMORY;
    }
    request->id = id;
    request->userId = userId;
    request->resourceId = resourceId;
    request->actionId = actionId;
    request->next = NULL;
    if (ws->lastRequest == NULL) {
        ws->requests = request;
    } else {
        ws->lastRequest->next = request;
    }
    ws->lastRequest = request;
    ws->requestCount++;
    if (id > ws->maxRequestId) {
        ws->maxRequestId = id;
    }
    return RB_OK;
}

RbStatus workspace_delete_request(Workspace *ws, int id)
{
    Request *previous = NULL;
    Request *request = ws->requests;
    while (request != NULL && request->id != id) {
        previous = request;
        request = request->next;
    }
    if (request == NULL) {
        return RB_ERR_UNKNOWN_REQUEST;
    }
    if (previous == NULL) {
        ws->requests = request->next;
    } else {
        previous->next = request->next;
    }
    if (ws->lastRequest == request) {
        ws->lastRequest = previous;
    }
    ws->requestCount--;
    rb_free(request);
    return RB_OK;
}

int workspace_next_request_id(const Workspace *ws)
{
    if (ws->maxRequestId < INT_MAX) {
        return ws->maxRequestId + 1;
    }
    int id = 1;
    while (find_request(ws, id) != NULL) {
        id++;
    }
    return id;
}
