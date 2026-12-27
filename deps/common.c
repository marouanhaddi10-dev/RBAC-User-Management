#include "common.h"

#include <string.h>

const char *status_message(RbStatus status)
{
    switch (status) {
    case RB_OK:
        return "Done.";
    case RB_ERR_MEMORY:
        return "Not enough memory. Nothing was changed.";
    case RB_ERR_LIMIT:
        return "The documented size limit of this workspace is reached.";
    case RB_ERR_INVALID_ID:
        return "An ID must be a positive whole number.";
    case RB_ERR_INVALID_NAME:
        return "A name needs 1 to 80 bytes of text without control characters.";
    case RB_ERR_DUPLICATE_ID:
        return "This ID is already used.";
    case RB_ERR_UNKNOWN_ROLE:
        return "This role does not exist.";
    case RB_ERR_UNKNOWN_PARENT:
        return "The parent role does not exist.";
    case RB_ERR_SELF_PARENT:
        return "A role cannot be its own parent.";
    case RB_ERR_CYCLE:
        return "This would create a cycle: the new parent is inside the moved subtree.";
    case RB_ERR_ROOT_PROTECTED:
        return "The root role cannot be moved or deleted.";
    case RB_ERR_MULTIPLE_ROOTS:
        return "Only one role may have an empty parent.";
    case RB_ERR_NO_ROOT:
        return "Exactly one role must have an empty parent (the root).";
    case RB_ERR_DUPLICATE_ORDER:
        return "Two children of the same parent have the same sibling_order.";
    case RB_ERR_HAS_CHILDREN:
        return "This role has child roles. Move or delete its children first.";
    case RB_ERR_HAS_USERS:
        return "This role is assigned to users. Remove these assignments first.";
    case RB_ERR_UNKNOWN_USER:
        return "This user does not exist.";
    case RB_ERR_UNKNOWN_RESOURCE:
        return "This resource does not exist.";
    case RB_ERR_UNKNOWN_ACTION:
        return "This action does not exist.";
    case RB_ERR_UNKNOWN_REQUEST:
        return "This request does not exist.";
    case RB_ERR_DUPLICATE_ASSIGNMENT:
        return "The user already has this role.";
    case RB_ERR_NOT_ASSIGNED:
        return "The user does not have this role.";
    case RB_ERR_DUPLICATE_GRANT:
        return "The role already has this direct grant.";
    case RB_ERR_NOT_GRANTED:
        return "The role has no such direct grant. An inherited grant must be revoked at its source.";
    case RB_ERR_IN_USE:
        return "Direct grants still use this item. Revoke these grants first.";
    case RB_ERR_EMPTY:
        return "The structure is empty.";
    case RB_ERR_FORMAT:
        return "The file content is not valid.";
    case RB_ERR_IO:
        return "The file could not be read or written.";
    }
    return "Unknown status.";
}

static int utf8_sequence(const unsigned char *s)
{
    if (s[0] < 0x80) {
        return 1;
    }
    if (s[0] >= 0xC2 && s[0] <= 0xDF) {
        if ((s[1] & 0xC0) == 0x80) {
            return 2;
        }
        return 0;
    }
    if (s[0] >= 0xE0 && s[0] <= 0xEF) {
        if ((s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80) {
            return 0;
        }
        if (s[0] == 0xE0 && s[1] < 0xA0) {
            return 0;
        }
        if (s[0] == 0xED && s[1] > 0x9F) {
            return 0;
        }
        return 3;
    }
    if (s[0] >= 0xF0 && s[0] <= 0xF4) {
        if ((s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80 || (s[3] & 0xC0) != 0x80) {
            return 0;
        }
        if (s[0] == 0xF0 && s[1] < 0x90) {
            return 0;
        }
        if (s[0] == 0xF4 && s[1] > 0x8F) {
            return 0;
        }
        return 4;
    }
    return 0;
}

bool name_is_valid(const char *name)
{
    if (name == NULL) {
        return false;
    }
    size_t length = strlen(name);
    if (length == 0 || length > RB_NAME_MAX) {
        return false;
    }
    const unsigned char *s = (const unsigned char *)name;
    bool visible = false;
    while (*s != '\0') {
        int size = utf8_sequence(s);
        if (size == 0 || *s < 0x20 || *s == 0x7F) {
            return false;
        }
        if (*s != ' ') {
            visible = true;
        }
        s += size;
    }
    return visible;
}

void name_copy(char target[RB_NAME_MAX + 1], const char *source)
{
    size_t length = strlen(source);
    if (length > RB_NAME_MAX) {
        length = RB_NAME_MAX;
    }
    memcpy(target, source, length);
    target[length] = '\0';
}
