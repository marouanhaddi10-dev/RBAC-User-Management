#include "demo_data.h"

static bool build_roles(RoleTree *tree)
{
    return role_tree_add(tree, 70, "Engineering", 40) == RB_OK
        && role_tree_add(tree, 10, "Audit", 40) == RB_OK
        && role_tree_add(tree, 50, "Sales", 40) == RB_OK
        && role_tree_add(tree, 20, "Junior", 70) == RB_OK;
}

static bool build_catalogue(Workspace *ws)
{
    return workspace_add_resource(ws, 1, "Repo") == RB_OK
        && workspace_add_resource(ws, 2, "Logs") == RB_OK
        && workspace_add_resource(ws, 3, "Handbook") == RB_OK
        && workspace_add_action(ws, 1, "Read") == RB_OK
        && workspace_add_action(ws, 2, "Write") == RB_OK;
}

static bool build_users(Workspace *ws)
{
    return workspace_add_user(ws, 1, "Aya") == RB_OK
        && workspace_add_user(ws, 2, "Sami") == RB_OK
        && workspace_add_user(ws, 3, "Lina") == RB_OK
        && workspace_add_user(ws, 4, "Noor") == RB_OK
        && workspace_add_user(ws, 5, "Ilyas") == RB_OK
        && workspace_add_user(ws, 6, "Omar") == RB_OK;
}

static bool build_assignments(Workspace *ws)
{
    return workspace_assign(ws, 1, 20) == RB_OK
        && workspace_assign(ws, 2, 10) == RB_OK
        && workspace_assign(ws, 3, 20) == RB_OK
        && workspace_assign(ws, 3, 10) == RB_OK
        && workspace_assign(ws, 5, 70) == RB_OK
        && workspace_assign(ws, 6, 50) == RB_OK;
}

static bool build_grants(Workspace *ws)
{
    return workspace_grant(ws, 40, 3, 1) == RB_OK
        && workspace_grant(ws, 70, 1, 1) == RB_OK
        && workspace_grant(ws, 20, 1, 2) == RB_OK
        && workspace_grant(ws, 10, 2, 1) == RB_OK;
}

Workspace *demo_workspace_create(void)
{
    Workspace *ws = NULL;
    if (workspace_create(40, "Org", &ws) != RB_OK) {
        return NULL;
    }
    bool ok = build_roles(workspace_roles(ws));
    ok = ok && build_catalogue(ws);
    ok = ok && build_users(ws);
    ok = ok && build_assignments(ws);
    ok = ok && build_grants(ws);
    if (!ok) {
        workspace_destroy(ws);
        return NULL;
    }
    return ws;
}
