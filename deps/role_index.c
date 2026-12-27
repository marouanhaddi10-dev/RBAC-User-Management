#include "role_index.h"

void index_init(RoleIndex *index)
{
    index->root = NULL;
    index->size = 0;
}

static void free_nodes(RoleIndexNode *root)
{
    if (root == NULL) {
        return;
    }
    free_nodes(root->left);
    free_nodes(root->right);
    rb_free(root);
}

void index_clear(RoleIndex *index)
{
    free_nodes(index->root);
    index_init(index);
}

Role *index_find(const RoleIndex *index, int key, int *comparisons)
{
    const RoleIndexNode *current = index->root;
    int examined = 0;
    Role *found = NULL;
    while (current != NULL && found == NULL) {
        examined++;
        if (key < current->key) {
            current = current->left;
        } else if (key > current->key) {
            current = current->right;
        } else {
            found = current->role;
        }
    }
    if (comparisons != NULL) {
        *comparisons = examined;
    }
    return found;
}

RbStatus index_insert(RoleIndex *index, int key, Role *role)
{
    RoleIndexNode *current = index->root;
    RoleIndexNode *parent = NULL;
    while (current != NULL) {
        parent = current;
        if (key < current->key) {
            current = current->left;
        } else if (key > current->key) {
            current = current->right;
        } else {
            return RB_ERR_DUPLICATE_ID;
        }
    }
    RoleIndexNode *node = rb_malloc(sizeof *node);
    if (node == NULL) {
        return RB_ERR_MEMORY;
    }
    node->key = key;
    node->role = role;
    node->left = NULL;
    node->right = NULL;
    if (parent == NULL) {
        index->root = node;
    } else if (key < parent->key) {
        parent->left = node;
    } else {
        parent->right = node;
    }
    index->size++;
    return RB_OK;
}

static void remove_simple_node(RoleIndex *index, RoleIndexNode *current, RoleIndexNode *parent)
{
    RoleIndexNode *child = current->left;
    if (child == NULL) {
        child = current->right;
    }
    if (parent == NULL) {
        index->root = child;
    } else if (current == parent->left) {
        parent->left = child;
    } else {
        parent->right = child;
    }
    rb_free(current);
}

static void remove_node_with_two_children(RoleIndex *index, RoleIndexNode *current)
{
    RoleIndexNode *successorParent = current;
    RoleIndexNode *successor = current->right;
    while (successor->left != NULL) {
        successorParent = successor;
        successor = successor->left;
    }
    current->key = successor->key;
    current->role = successor->role;
    remove_simple_node(index, successor, successorParent);
}

RbStatus index_remove(RoleIndex *index, int key)
{
    RoleIndexNode *current = index->root;
    RoleIndexNode *parent = NULL;
    while (current != NULL && current->key != key) {
        parent = current;
        if (key < current->key) {
            current = current->left;
        } else {
            current = current->right;
        }
    }
    if (current == NULL) {
        return RB_ERR_UNKNOWN_ROLE;
    }
    if (current->left != NULL && current->right != NULL) {
        remove_node_with_two_children(index, current);
    } else {
        remove_simple_node(index, current, parent);
    }
    index->size--;
    return RB_OK;
}

static int height_of(const RoleIndexNode *root)
{
    if (root == NULL) {
        return 0;
    }
    int left = height_of(root->left);
    int right = height_of(root->right);
    if (left > right) {
        return left + 1;
    }
    return right + 1;
}

int index_height(const RoleIndex *index)
{
    return height_of(index->root);
}
