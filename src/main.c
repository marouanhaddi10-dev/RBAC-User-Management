/*
 * RBAC-User-Management - console demo of the "Users and permissions" part.
 *
 * The algorithms live in src/workspace.c (users, assignments, grants) and in
 * deps/role_tree.c (grant state). This file only reads input and prints.
 *
 *   Run with no argument : interactive menu.
 *   Run with --demo      : scripted walk-through (no typing needed).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "demo_data.h"

static void print_status(RbStatus status)
{
    printf("  -> %s\n", status_message(status));
}

static void print_users(const Workspace *ws)
{
    printf("\nUsers (%d):\n", workspace_user_count(ws));
    for (const User *user = workspace_users(ws); user != NULL; user = user->next) {
        printf("  [%d] %-8s roles:", user->id, user->name);
        if (user->assignments == NULL) {
            printf(" (none)");
        }
        for (const Assignment *link = user->assignments; link != NULL; link = link->next) {
            printf(" %s[%d]", role_name(link->role), role_id(link->role));
        }
        printf("\n");
    }
}

static void print_roles_rec(const Role *role, int depth)
{
    printf("  %*s%s [%d]\n", depth * 3, "", role_name(role), role_id(role));
    for (const Role *child = role_first_child(role); child != NULL; child = role_next_sibling(child)) {
        print_roles_rec(child, depth + 1);
    }
}

static void print_roles(const Workspace *ws)
{
    printf("\nRole tree (DFS preorder):\n");
    print_roles_rec(role_tree_root(workspace_roles(ws)), 0);
}

static const char *grant_label(GrantState state)
{
    switch (state) {
    case GRANT_DIRECT:
        return "Direct";
    case GRANT_INHERITED:
        return "Inherited";
    case GRANT_BOTH:
        return "Both";
    default:
        return "-";
    }
}

static void print_matrix_rec(const Workspace *ws, const Role *role, int depth)
{
    printf("  %*s%-*s", depth * 2, "", 14 - depth * 2, role_name(role));
    for (const Item *res = workspace_resources(ws); res != NULL; res = res->next) {
        for (const Item *act = workspace_actions(ws); act != NULL; act = act->next) {
            const Role *source = NULL;
            printf(" %-10s", grant_label(role_grant_state(role, res->id, act->id, &source)));
        }
    }
    printf("\n");
    for (const Role *child = role_first_child(role); child != NULL; child = role_next_sibling(child)) {
        print_matrix_rec(ws, child, depth + 1);
    }
}

static void print_matrix(const Workspace *ws)
{
    printf("\nPermission matrix (rows = roles in DFS order, columns = resource:action)\n");
    printf("  %-14s", "");
    for (const Item *res = workspace_resources(ws); res != NULL; res = res->next) {
        for (const Item *act = workspace_actions(ws); act != NULL; act = act->next) {
            char head[2 * RB_NAME_MAX + 2];
            snprintf(head, sizeof head, "%s:%s", res->name, act->name);
            printf(" %-10.10s", head);
        }
    }
    printf("\n");
    print_matrix_rec(ws, role_tree_root(workspace_roles(ws)), 0);
}

static void print_catalogue(const Workspace *ws)
{
    printf("\nResources:");
    for (const Item *item = workspace_resources(ws); item != NULL; item = item->next) {
        printf(" %s[%d]", item->name, item->id);
    }
    printf("\nActions:  ");
    for (const Item *item = workspace_actions(ws); item != NULL; item = item->next) {
        printf(" %s[%d]", item->name, item->id);
    }
    printf("\n");
}

/* ---------- scripted demo ---------- */

static void demo(Workspace *ws)
{
    printf("=== RBAC-User-Management : scripted demo ===\n");
    print_roles(ws);
    print_catalogue(ws);
    print_users(ws);
    print_matrix(ws);

    printf("\n1) Add user 7 'Yara'\n");
    print_status(workspace_add_user(ws, 7, "Yara"));
    printf("2) Add user 7 again (duplicate ID)\n");
    print_status(workspace_add_user(ws, 7, "Other"));
    printf("3) Assign Yara to Engineering [70]\n");
    print_status(workspace_assign(ws, 7, 70));
    printf("4) Assign Yara to Engineering [70] again (duplicate assignment)\n");
    print_status(workspace_assign(ws, 7, 70));
    printf("5) Assign Yara to unknown role 999\n");
    print_status(workspace_assign(ws, 7, 999));
    printf("6) Unassign Yara from Audit [10] (never assigned)\n");
    print_status(workspace_unassign(ws, 7, 10));
    printf("7) Rename Yara to 'Yara B.'\n");
    print_status(workspace_rename_user(ws, 7, "Yara B."));
    print_users(ws);

    printf("\n8) Grant Engineering [70] Write on Repo -> direct grant\n");
    print_status(workspace_grant(ws, 70, 1, 2));
    printf("9) Same grant again (duplicate)\n");
    print_status(workspace_grant(ws, 70, 1, 2));
    printf("10) Junior [20] already has Write on Repo directly: Engineering's grant makes it Both\n");
    print_matrix(ws);
    printf("\n11) Revoke Junior's direct Write on Repo -> only Inherited remains\n");
    print_status(workspace_revoke(ws, 20, 1, 2));
    print_matrix(ws);
    printf("12) Revoke an inherited right on Junior (it must be revoked at its source)\n");
    print_status(workspace_revoke(ws, 20, 1, 2));

    printf("\n13) Delete resource Repo [1] while grants still use it\n");
    print_status(workspace_delete_resource(ws, 1));
    printf("14) Delete role Junior [20] while users have it\n");
    print_status(workspace_delete_role(ws, 20));
    printf("15) Delete user 7 (Yara), then user 99 (unknown)\n");
    print_status(workspace_delete_user(ws, 7));
    print_status(workspace_delete_user(ws, 99));
    print_users(ws);
    printf("\n=== end of demo ===\n");
}

/* ---------- interactive menu ---------- */

static int read_int(const char *prompt, int *out)
{
    char line[64];
    printf("%s", prompt);
    if (fgets(line, sizeof line, stdin) == NULL) {
        return 0;
    }
    char *end = NULL;
    long value = strtol(line, &end, 10);
    if (end == line) {
        return 0;
    }
    *out = (int)value;
    return 1;
}

static int read_text(const char *prompt, char *buffer, size_t size)
{
    printf("%s", prompt);
    if (fgets(buffer, (int)size, stdin) == NULL) {
        return 0;
    }
    buffer[strcspn(buffer, "\r\n")] = '\0';
    return 1;
}

static void menu_text(void)
{
    printf("\n--- RBAC User Management ---\n"
           " 1 List users            2 Add user\n"
           " 3 Rename user           4 Delete user\n"
           " 5 Assign role           6 Unassign role\n"
           " 7 Grant (direct)        8 Revoke (direct)\n"
           " 9 Permission matrix    10 Role tree + catalogue\n"
           " 0 Quit\n");
}

static void interactive(Workspace *ws)
{
    int choice = -1;
    while (choice != 0) {
        menu_text();
        if (!read_int("Choice: ", &choice)) {
            return;
        }
        int a = 0;
        int b = 0;
        int c = 0;
        char name[RB_NAME_MAX + 2];
        switch (choice) {
        case 1:
            print_users(ws);
            break;
        case 2:
            if (read_int("User ID: ", &a) && read_text("Name: ", name, sizeof name)) {
                print_status(workspace_add_user(ws, a, name));
            }
            break;
        case 3:
            if (read_int("User ID: ", &a) && read_text("New name: ", name, sizeof name)) {
                print_status(workspace_rename_user(ws, a, name));
            }
            break;
        case 4:
            if (read_int("User ID: ", &a)) {
                print_status(workspace_delete_user(ws, a));
            }
            break;
        case 5:
            if (read_int("User ID: ", &a) && read_int("Role ID: ", &b)) {
                print_status(workspace_assign(ws, a, b));
            }
            break;
        case 6:
            if (read_int("User ID: ", &a) && read_int("Role ID: ", &b)) {
                print_status(workspace_unassign(ws, a, b));
            }
            break;
        case 7:
            if (read_int("Role ID: ", &a) && read_int("Resource ID: ", &b) && read_int("Action ID: ", &c)) {
                print_status(workspace_grant(ws, a, b, c));
            }
            break;
        case 8:
            if (read_int("Role ID: ", &a) && read_int("Resource ID: ", &b) && read_int("Action ID: ", &c)) {
                print_status(workspace_revoke(ws, a, b, c));
            }
            break;
        case 9:
            print_matrix(ws);
            break;
        case 10:
            print_roles(ws);
            print_catalogue(ws);
            break;
        case 0:
            break;
        default:
            printf("  Unknown choice.\n");
            break;
        }
    }
}

int main(int argc, char **argv)
{
    Workspace *ws = demo_workspace_create();
    if (ws == NULL) {
        fprintf(stderr, "Could not build the demo workspace.\n");
        return 1;
    }
    if (argc > 1 && strcmp(argv[1], "--demo") == 0) {
        demo(ws);
    } else {
        print_roles(ws);
        print_catalogue(ws);
        print_users(ws);
        interactive(ws);
    }
    workspace_destroy(ws);
    return 0;
}
