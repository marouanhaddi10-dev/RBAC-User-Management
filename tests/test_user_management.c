/*
 * Unit tests for the Users and permissions part.
 * Build: see Makefile (make test) or build.bat. Exit code 0 = all passed.
 */
#include <stdio.h>

#include "demo_data.h"

static int checks = 0;
static int failed = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        checks++;                                                            \
        if (!(cond)) {                                                       \
            failed++;                                                        \
            printf("FAIL line %d: %s\n", __LINE__, #cond);                   \
        }                                                                    \
    } while (0)

static int role_count_of(const Workspace *ws, int userId)
{
    int n = 0;
    const User *user = workspace_find_user(ws, userId);
    if (user == NULL) {
        return -1;
    }
    for (const Assignment *a = user->assignments; a != NULL; a = a->next) {
        n++;
    }
    return n;
}

static GrantState state_of(const Workspace *ws, int roleId, int res, int act)
{
    const Role *source = NULL;
    return role_grant_state(role_tree_find(workspace_roles(ws), roleId), res, act, &source);
}

static void test_users(void)
{
    Workspace *ws = demo_workspace_create();
    CHECK(ws != NULL);
    CHECK(workspace_user_count(ws) == 6);

    CHECK(workspace_add_user(ws, 7, "Yara") == RB_OK);
    CHECK(workspace_user_count(ws) == 7);
    CHECK(workspace_add_user(ws, 7, "Dup") == RB_ERR_DUPLICATE_ID);
    CHECK(workspace_add_user(ws, 0, "Zero") == RB_ERR_INVALID_ID);
    CHECK(workspace_add_user(ws, 8, "") == RB_ERR_INVALID_NAME);
    CHECK(workspace_user_count(ws) == 7);

    /* appended at the tail: iteration order is insertion order */
    const User *last = workspace_users(ws);
    while (last->next != NULL) {
        last = last->next;
    }
    CHECK(last->id == 7);

    CHECK(workspace_rename_user(ws, 7, "Yara B.") == RB_OK);
    CHECK(workspace_rename_user(ws, 99, "Nobody") == RB_ERR_UNKNOWN_USER);

    CHECK(workspace_delete_user(ws, 7) == RB_OK);
    CHECK(workspace_find_user(ws, 7) == NULL);
    CHECK(workspace_delete_user(ws, 7) == RB_ERR_UNKNOWN_USER);
    CHECK(workspace_user_count(ws) == 6);

    /* delete the first and a middle user: the list stays linked */
    CHECK(workspace_delete_user(ws, 1) == RB_OK);
    CHECK(workspace_delete_user(ws, 4) == RB_OK);
    CHECK(workspace_user_count(ws) == 4);
    CHECK(workspace_users(ws)->id == 2);
    workspace_destroy(ws);
}

static void test_assignments(void)
{
    Workspace *ws = demo_workspace_create();
    CHECK(role_count_of(ws, 3) == 2);
    CHECK(workspace_assign(ws, 3, 20) == RB_ERR_DUPLICATE_ASSIGNMENT);
    CHECK(workspace_assign(ws, 3, 50) == RB_OK);
    CHECK(role_count_of(ws, 3) == 3);
    CHECK(workspace_assign(ws, 99, 50) == RB_ERR_UNKNOWN_USER);
    CHECK(workspace_assign(ws, 3, 999) == RB_ERR_UNKNOWN_ROLE);

    CHECK(workspace_unassign(ws, 3, 50) == RB_OK);
    CHECK(workspace_unassign(ws, 3, 50) == RB_ERR_NOT_ASSIGNED);
    CHECK(role_count_of(ws, 3) == 2);
    /* remove the head of the list, then the last one */
    CHECK(workspace_unassign(ws, 3, 20) == RB_OK);
    CHECK(workspace_unassign(ws, 3, 10) == RB_OK);
    CHECK(role_count_of(ws, 3) == 0);

    /* roles still used by users cannot be deleted */
    CHECK(workspace_count_role_users(ws, role_tree_find(workspace_roles(ws), 50)) == 1);
    CHECK(workspace_delete_role(ws, 50) == RB_ERR_HAS_USERS);
    CHECK(workspace_unassign(ws, 6, 50) == RB_OK);
    CHECK(workspace_delete_role(ws, 50) == RB_OK);
    workspace_destroy(ws);
}

static void test_grants(void)
{
    Workspace *ws = demo_workspace_create();

    /* demo data: Engineering reads Repo directly, Junior inherits it */
    CHECK(state_of(ws, 70, 1, 1) == GRANT_DIRECT);
    CHECK(state_of(ws, 20, 1, 1) == GRANT_INHERITED);
    CHECK(state_of(ws, 10, 1, 1) == GRANT_NONE);
    CHECK(state_of(ws, 40, 3, 1) == GRANT_DIRECT);
    CHECK(state_of(ws, 20, 3, 1) == GRANT_INHERITED);

    /* Junior writes Repo directly; add the same right higher up -> Both */
    CHECK(state_of(ws, 20, 1, 2) == GRANT_DIRECT);
    CHECK(workspace_grant(ws, 70, 1, 2) == RB_OK);
    CHECK(state_of(ws, 20, 1, 2) == GRANT_BOTH);
    CHECK(workspace_grant(ws, 70, 1, 2) == RB_ERR_DUPLICATE_GRANT);

    /* revoking the direct grant on Both leaves the inherited right */
    CHECK(workspace_revoke(ws, 20, 1, 2) == RB_OK);
    CHECK(state_of(ws, 20, 1, 2) == GRANT_INHERITED);
    CHECK(workspace_revoke(ws, 20, 1, 2) == RB_ERR_NOT_GRANTED);

    /* additive only: a child grant never reaches the parent */
    CHECK(state_of(ws, 40, 1, 2) == GRANT_NONE);

    CHECK(workspace_grant(ws, 999, 1, 1) == RB_ERR_UNKNOWN_ROLE);
    CHECK(workspace_grant(ws, 10, 99, 1) == RB_ERR_UNKNOWN_RESOURCE);
    CHECK(workspace_grant(ws, 10, 1, 99) == RB_ERR_UNKNOWN_ACTION);
    workspace_destroy(ws);
}

static void test_in_use(void)
{
    Workspace *ws = demo_workspace_create();
    CHECK(workspace_delete_resource(ws, 1) == RB_ERR_IN_USE);
    CHECK(workspace_delete_action(ws, 1) == RB_ERR_IN_USE);
    CHECK(workspace_revoke(ws, 70, 1, 1) == RB_OK);
    CHECK(workspace_revoke(ws, 20, 1, 2) == RB_OK);
    CHECK(workspace_delete_resource(ws, 1) == RB_OK);
    CHECK(workspace_find_resource(ws, 1) == NULL);
    CHECK(workspace_delete_resource(ws, 1) == RB_ERR_UNKNOWN_RESOURCE);
    workspace_destroy(ws);
}

int main(void)
{
    test_users();
    test_assignments();
    test_grants();
    test_in_use();
    printf("%d checks, %d failed\n", checks, failed);
    return failed == 0 ? 0 : 1;
}
