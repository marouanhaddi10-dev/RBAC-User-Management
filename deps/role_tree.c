#include "role_tree_internal.h"

static Role *create_role(int id, const char *name)
{
    Role *role = rb_malloc(sizeof *role);
    if (role == NULL) {
        return NULL;
    }
    role->id = id;
    name_copy(role->name, name);
    role->parent = NULL;
    role->firstChild = NULL;
    role->lastChild = NULL;
    role->prevSibling = NULL;
    role->nextSibling = NULL;
    role->permissions = NULL;
    return role;
}

static void free_role(Role *role)
{
    Permission *permission = role->permissions;
    while (permission != NULL) {
        Permission *next = permission->next;
        rb_free(permission);
        permission = next;
    }
    rb_free(role);
}

static void free_subtree(Role *role)
{
    Role *child = role->firstChild;
    while (child != NULL) {
        Role *next = child->nextSibling;
        free_subtree(child);
        child = next;
    }
    free_role(role);
}

static void append_child(Role *parent, Role *child)
{
    child->parent = parent;
    child->nextSibling = NULL;
    child->prevSibling = parent->lastChild;
    if (parent->lastChild != NULL) {
        parent->lastChild->nextSibling = child;
    } else {
        parent->firstChild = child;
    }
    parent->lastChild = child;
}

static void detach_child(Role *child)
{
    if (child->prevSibling != NULL) {
        child->prevSibling->nextSibling = child->nextSibling;
    } else {
        child->parent->firstChild = child->nextSibling;
    }
    if (child->nextSibling != NULL) {
        child->nextSibling->prevSibling = child->prevSibling;
    } else {
        child->parent->lastChild = child->prevSibling;
    }
    child->parent = NULL;
    child->prevSibling = NULL;
    child->nextSibling = NULL;
}

static RoleTree *create_empty_tree(void)
{
    RoleTree *tree = rb_malloc(sizeof *tree);
    if (tree == NULL) {
        return NULL;
    }
    tree->root = NULL;
    index_init(&tree->index);
    return tree;
}

RbStatus role_tree_create(int rootId, const char *rootName, RoleTree **out)
{
    if (rootId <= 0) {
        return RB_ERR_INVALID_ID;
    }
    if (!name_is_valid(rootName)) {
        return RB_ERR_INVALID_NAME;
    }
    RoleTree *tree = create_empty_tree();
    if (tree == NULL) {
        return RB_ERR_MEMORY;
    }
    tree->root = create_role(rootId, rootName);
    if (tree->root == NULL || index_insert(&tree->index, rootId, tree->root) != RB_OK) {
        role_tree_destroy(tree);
        return RB_ERR_MEMORY;
    }
    *out = tree;
    return RB_OK;
}

void role_tree_destroy(RoleTree *tree)
{
    if (tree == NULL) {
        return;
    }
    if (tree->root != NULL) {
        free_subtree(tree->root);
    }
    index_clear(&tree->index);
    rb_free(tree);
}

typedef struct SortedSpec {
    const RoleSpec *spec;
    struct SortedSpec *next;
} SortedSpec;

static RbStatus index_all_roles(RoleTree *tree, const RoleSpec *specs, const RoleSpec **bad)
{
    for (const RoleSpec *spec = specs; spec != NULL; spec = spec->next) {
        *bad = spec;
        if (tree->index.size >= RB_MAX_ROLES) {
            return RB_ERR_LIMIT;
        }
        if (spec->id <= 0) {
            return RB_ERR_INVALID_ID;
        }
        if (!name_is_valid(spec->name)) {
            return RB_ERR_INVALID_NAME;
        }
        Role *role = create_role(spec->id, spec->name);
        if (role == NULL) {
            return RB_ERR_MEMORY;
        }
        RbStatus status = index_insert(&tree->index, spec->id, role);
        if (status != RB_OK) {
            free_role(role);
            return status;
        }
    }
    return RB_OK;
}

static RbStatus resolve_parents(RoleTree *tree, const RoleSpec *specs, const RoleSpec **bad)
{
    Role *root = NULL;
    for (const RoleSpec *spec = specs; spec != NULL; spec = spec->next) {
        Role *role = role_tree_find(tree, spec->id);
        *bad = spec;
        if (spec->isRoot) {
            if (root != NULL) {
                return RB_ERR_MULTIPLE_ROOTS;
            }
            root = role;
            continue;
        }
        if (spec->parentId == spec->id) {
            return RB_ERR_SELF_PARENT;
        }
        role->parent = role_tree_find(tree, spec->parentId);
        if (role->parent == NULL) {
            return RB_ERR_UNKNOWN_PARENT;
        }
    }
    *bad = specs;
    if (root != NULL) {
        return RB_OK;
    }
    return RB_ERR_NO_ROOT;
}

static RbStatus reject_cycles(const RoleTree *tree, const RoleSpec *specs, const RoleSpec **bad)
{
    for (const RoleSpec *spec = specs; spec != NULL; spec = spec->next) {
        const Role *role = role_tree_find(tree, spec->id);
        int steps = 0;
        while (role->parent != NULL) {
            role = role->parent;
            steps++;
            if (steps >= tree->index.size) {
                *bad = spec;
                return RB_ERR_CYCLE;
            }
        }
    }
    return RB_OK;
}

static bool same_position(const RoleSpec *a, const RoleSpec *b)
{
    return !a->isRoot && !b->isRoot && a->parentId == b->parentId
        && a->siblingOrder == b->siblingOrder;
}

static RbStatus insert_sorted(SortedSpec **head, const RoleSpec *spec)
{
    SortedSpec *previous = NULL;
    SortedSpec *current = *head;
    while (current != NULL && current->spec->siblingOrder <= spec->siblingOrder) {
        if (same_position(current->spec, spec)) {
            return RB_ERR_DUPLICATE_ORDER;
        }
        previous = current;
        current = current->next;
    }
    SortedSpec *node = rb_malloc(sizeof *node);
    if (node == NULL) {
        return RB_ERR_MEMORY;
    }
    node->spec = spec;
    node->next = current;
    if (previous == NULL) {
        *head = node;
    } else {
        previous->next = node;
    }
    return RB_OK;
}

static void free_sorted(SortedSpec *head)
{
    while (head != NULL) {
        SortedSpec *next = head->next;
        rb_free(head);
        head = next;
    }
}

static RbStatus link_children(RoleTree *tree, const RoleSpec *specs, const RoleSpec **bad)
{
    SortedSpec *sorted = NULL;
    RbStatus status = RB_OK;
    for (const RoleSpec *spec = specs; spec != NULL && status == RB_OK; spec = spec->next) {
        *bad = spec;
        status = insert_sorted(&sorted, spec);
    }
    for (const SortedSpec *node = sorted; node != NULL && status == RB_OK; node = node->next) {
        Role *role = role_tree_find(tree, node->spec->id);
        if (node->spec->isRoot) {
            tree->root = role;
        } else {
            append_child(role->parent, role);
        }
    }
    free_sorted(sorted);
    return status;
}

static void free_indexed_role(const RoleIndexNode *node)
{
    if (node == NULL) {
        return;
    }
    free_indexed_role(node->left);
    free_role(node->role);
    free_indexed_role(node->right);
}

static void destroy_unlinked_tree(RoleTree *tree)
{
    free_indexed_role(tree->index.root);
    index_clear(&tree->index);
    rb_free(tree);
}

RbStatus role_tree_build(const RoleSpec *specs, RoleTree **out, const RoleSpec **badSpec)
{
    const RoleSpec *bad = NULL;
    RoleTree *tree = create_empty_tree();
    if (tree == NULL) {
        return RB_ERR_MEMORY;
    }
    RbStatus status = index_all_roles(tree, specs, &bad);
    if (status == RB_OK) {
        status = resolve_parents(tree, specs, &bad);
    }
    if (status == RB_OK) {
        status = reject_cycles(tree, specs, &bad);
    }
    if (status == RB_OK) {
        status = link_children(tree, specs, &bad);
    }
    if (status != RB_OK) {
        destroy_unlinked_tree(tree);
        if (badSpec != NULL) {
            *badSpec = bad;
        }
        return status;
    }
    *out = tree;
    return RB_OK;
}

Role *role_tree_root(const RoleTree *tree)
{
    return tree->root;
}
int role_tree_size(const RoleTree *tree)
{
    return tree->index.size;
}
const RoleIndex *role_tree_index(const RoleTree *tree)
{
    return &tree->index;
}
Role *role_tree_find(const RoleTree *tree, int id)
{
    return index_find(&tree->index, id, NULL);
}

int role_id(const Role *role)
{
    return role->id;
}
const char *role_name(const Role *role)
{
    return role->name;
}
Role *role_parent(const Role *role)
{
    return role->parent;
}
Role *role_first_child(const Role *role)
{
    return role->firstChild;
}
Role *role_next_sibling(const Role *role)
{
    return role->nextSibling;
}

int role_depth(const Role *role)
{
    int depth = 0;
    while (role->parent != NULL) {
        depth = depth + 1;
        role = role->parent;
    }
    return depth;
}

int role_degree(const Role *role)
{
    int degree = 0;
    for (const Role *child = role->firstChild; child != NULL; child = child->nextSibling) {
        degree++;
    }
    return degree;
}

int role_height(const Role *role)
{
    int tallest = 0;
    for (const Role *child = role->firstChild; child != NULL; child = child->nextSibling) {
        int height = role_height(child);
        if (height > tallest) {
            tallest = height;
        }
    }
    return tallest + 1;
}

bool role_is_ancestor_or_self(const Role *candidate, const Role *role)
{
    while (role != NULL) {
        if (role == candidate) {
            return true;
        }
        role = role->parent;
    }
    return false;
}

RbStatus role_tree_add(RoleTree *tree, int id, const char *name, int parentId)
{
    if (id <= 0) {
        return RB_ERR_INVALID_ID;
    }
    if (!name_is_valid(name)) {
        return RB_ERR_INVALID_NAME;
    }
    if (id == parentId) {
        return RB_ERR_SELF_PARENT;
    }
    if (role_tree_find(tree, id) != NULL) {
        return RB_ERR_DUPLICATE_ID;
    }
    Role *parent = role_tree_find(tree, parentId);
    if (parent == NULL) {
        return RB_ERR_UNKNOWN_PARENT;
    }
    if (tree->index.size >= RB_MAX_ROLES) {
        return RB_ERR_LIMIT;
    }

    Role *role = create_role(id, name);
    if (role == NULL) {
        return RB_ERR_MEMORY;
    }
    RbStatus status = index_insert(&tree->index, id, role);
    if (status != RB_OK) {
        free_role(role);
        return status;
    }
    append_child(parent, role);
    return RB_OK;
}

RbStatus role_tree_rename(RoleTree *tree, int id, const char *name)
{
    Role *role = role_tree_find(tree, id);
    if (role == NULL) {
        return RB_ERR_UNKNOWN_ROLE;
    }
    if (!name_is_valid(name)) {
        return RB_ERR_INVALID_NAME;
    }
    name_copy(role->name, name);
    return RB_OK;
}

RbStatus role_tree_move(RoleTree *tree, int id, int newParentId)
{
    Role *role = role_tree_find(tree, id);
    if (role == NULL) {
        return RB_ERR_UNKNOWN_ROLE;
    }
    if (role == tree->root) {
        return RB_ERR_ROOT_PROTECTED;
    }
    Role *newParent = role_tree_find(tree, newParentId);
    if (newParent == NULL) {
        return RB_ERR_UNKNOWN_PARENT;
    }
    if (newParent == role) {
        return RB_ERR_SELF_PARENT;
    }
    if (role_is_ancestor_or_self(role, newParent)) {
        return RB_ERR_CYCLE;
    }

    detach_child(role);
    append_child(newParent, role);
    return RB_OK;
}

RbStatus role_tree_delete_leaf(RoleTree *tree, int id)
{
    Role *role = role_tree_find(tree, id);
    if (role == NULL) {
        return RB_ERR_UNKNOWN_ROLE;
    }
    if (role == tree->root) {
        return RB_ERR_ROOT_PROTECTED;
    }
    if (role->firstChild != NULL) {
        return RB_ERR_HAS_CHILDREN;
    }
    index_remove(&tree->index, id);
    detach_child(role);
    free_role(role);
    return RB_OK;
}

int role_dfs(const Role *start)
{
    if (start == NULL) {
        return 0;
    }
    int visits = 1;
    const Role *child = start->firstChild;
    while (child != NULL) {
        visits += role_dfs(child);
        child = child->nextSibling;
    }
    return visits;
}

const Permission *role_permissions(const Role *role)
{
    return role->permissions;
}

bool role_grants(const Role *role, int resourceId, int actionId, long long *comparisons)
{
    bool found = false;
    const Permission *permission = role->permissions;
    while (permission != NULL && !found) {
        if (comparisons != NULL) {
            (*comparisons)++;
        }
        found = permission->resourceId == resourceId && permission->actionId == actionId;
        permission = permission->next;
    }
    return found;
}

RbStatus role_add_permission(Role *role, int resourceId, int actionId)
{
    if (resourceId <= 0 || actionId <= 0) {
        return RB_ERR_INVALID_ID;
    }

    Permission *current = role->permissions;
    Permission *previous = NULL;
    while (current != NULL) {
        if (current->resourceId == resourceId && current->actionId == actionId) {
            return RB_ERR_DUPLICATE_GRANT;
        }
        previous = current;
        current = current->next;
    }

    Permission *newNode = rb_malloc(sizeof *newNode);
    if (newNode == NULL) {
        return RB_ERR_MEMORY;
    }
    newNode->resourceId = resourceId;
    newNode->actionId = actionId;
    newNode->next = NULL;

    if (previous == NULL) {
        role->permissions = newNode;
    } else {
        previous->next = newNode;
    }
    return RB_OK;
}

RbStatus role_remove_permission(Role *role, int resourceId, int actionId)
{

    Permission *current = role->permissions;
    Permission *previous = NULL;
    while (current != NULL) {
        if (current->resourceId == resourceId && current->actionId == actionId) {
            if (previous == NULL) {
                role->permissions = current->next;
            } else {
                previous->next = current->next;
            }
            rb_free(current);
            return RB_OK;
        }
        previous = current;
        current = current->next;
    }
    return RB_ERR_NOT_GRANTED;
}

GrantState role_grant_state(const Role *role, int resourceId, int actionId, const Role **source)
{
    bool direct = role_grants(role, resourceId, actionId, NULL);
    const Role *ancestor = role->parent;
    while (ancestor != NULL && !role_grants(ancestor, resourceId, actionId, NULL)) {
        ancestor = ancestor->parent;
    }
    if (source != NULL) {
        *source = ancestor;
    }
    if (direct && ancestor != NULL) {
        return GRANT_BOTH;
    }
    if (direct) {
        return GRANT_DIRECT;
    }
    if (ancestor != NULL) {
        return GRANT_INHERITED;
    }
    return GRANT_NONE;
}

typedef struct {
    const RoleTree *tree;
    int visited;
    bool valid;
} TreeCheck;

static void check_links(const Role *role, TreeCheck *check)
{
    if (role == NULL) {
        return;
    }
    check->visited++;
    if (role_tree_find(check->tree, role->id) != role) {
        check->valid = false;
    }
    const Role *previous = NULL;
    for (const Role *child = role->firstChild; child != NULL; child = child->nextSibling) {
        if (child->parent != role || child->prevSibling != previous) {
            check->valid = false;
        }
        check_links(child, check);
        previous = child;
    }
    if (role->lastChild != previous) {
        check->valid = false;
    }
}

typedef struct {
    int count;
    int previousKey;
    bool valid;
} IndexCheck;

static void check_order(const RoleIndexNode *node, IndexCheck *check)
{
    if (node == NULL) {
        return;
    }
    check_order(node->left, check);
    if (node->key <= check->previousKey || node->role->id != node->key) {
        check->valid = false;
    }
    check->previousKey = node->key;
    check->count++;
    check_order(node->right, check);
}

bool role_tree_is_consistent(const RoleTree *tree)
{
    const Role *root = tree->root;
    if (root == NULL || root->parent != NULL || root->prevSibling != NULL
        || root->nextSibling != NULL) return false;
    TreeCheck links = { tree, 0, true };
    check_links(root, &links);
    IndexCheck order = { 0, 0, true };
    check_order(tree->index.root, &order);
    return links.valid && order.valid && links.visited == tree->index.size
        && order.count == tree->index.size;
}
