#include "app.h"

#include <shlwapi.h>
#include <stdio.h>

static HWND filter, users, usersLabel;
static HWND userLabel, userId, userName, addButton, renameButton, deleteButton;
static HWND rolesLabel, userRoles, unassignButton, assignLabel, assignRole, assignButton;
static int selectedUser;

void users_create(HWND page)
{
    usersLabel = make_label(page, L"Users");
    filter = make_edit(page, L"Filter by name or ID", ID_USER_FILTER);
    users = make_list(page, ID_USER_LIST);
    list_column(users, 0, L"ID", 60);
    list_column(users, 1, L"Name", 130);
    list_column(users, 2, L"Assigned roles", 230);
    userLabel = make_label(page, L"User: ID and name");
    userId = make_edit(page, L"ID", ID_USER_ID);
    userName = make_edit(page, L"Name", ID_USER_NAME);
    addButton = make_button(page, L"&Add", ID_ADD_USER);
    renameButton = make_button(page, L"&Rename", ID_RENAME_USER);
    deleteButton = make_button(page, L"&Delete", ID_DELETE_USER);
    rolesLabel = make_label(page, L"Roles of the selected user");
    userRoles = make_list(page, ID_USER_ROLES);
    list_column(userRoles, 0, L"Role", 150);
    list_column(userRoles, 1, L"ID", 60);
    list_column(userRoles, 2, L"Depth", 60);
    unassignButton = make_button(page, L"Re&move the selected role", ID_UNASSIGN);
    assignLabel = make_label(page, L"Assign another role");
    assignRole = make_combo(page, ID_ASSIGN_ROLE, false);
    assignButton = make_button(page, L"A&ssign", ID_ASSIGN);
}

void users_layout(int width, int height)
{
    int form = 310, x = width - form - 10, listWidth = x - 26;
    place(usersLabel, 10, 12, 60, 20);
    place(filter, 74, 8, listWidth - 64, 26);
    place(users, 10, 42, listWidth, height - 52);
    place(userLabel, x, 12, form, 20);
    place(userId, x, 34, 70, 26);
    place(userName, x + 76, 34, form - 76, 26);
    place(addButton, x, 68, 98, 28);
    place(renameButton, x + 106, 68, 98, 28);
    place(deleteButton, x + 212, 68, 98, 28);
    place(rolesLabel, x, 116, form, 20);
    place(userRoles, x, 138, form, height - 138 - 122);
    place(unassignButton, x, height - 114, form, 28);
    place(assignLabel, x, height - 74, form, 20);
    place(assignRole, x, height - 50, form - 84, 300);
    place(assignButton, x + form - 78, height - 51, 78, 28);
}

static void append_assignments(StrBuf *out, const User *user)
{
    if (user->assignments == NULL) {
        strbuf_append(out, "(none)");
    }
    for (const Assignment *a = user->assignments; a != NULL; a = a->next) {
        strbuf_append(out, role_name(a->role));
        if (a->next != NULL) {
            strbuf_append(out, ", ");
        }
    }
}

static bool matches_filter(const User *user, const wchar_t *wanted)
{
    wchar_t id[16];
    wsprintfW(id, L"%d", user->id);
    return wanted[0] == L'\0' || lstrcmpW(id, wanted) == 0 || StrStrIW(wide(user->name), wanted) != NULL;
}

static void fill_users(void)
{
    wchar_t wanted[128];
    GetWindowTextW(filter, wanted, 128);
    SendMessageW(users, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(users);
    for (const User *user = workspace_users(app.ws); user != NULL; user = user->next) {
        if (!matches_filter(user, wanted)) {
            continue;
        }
        char id[16];
        StrBuf roles;
        snprintf(id, sizeof id, "%d", user->id);
        strbuf_init(&roles);
        append_assignments(&roles, user);
        int row = list_add(users, id, user->id);
        list_set(users, row, 1, user->name);
        list_set(users, row, 2, strbuf_text(&roles));
        strbuf_free(&roles);
    }
    if (selectedUser != 0) {
        list_select_data(users, selectedUser);
    }
    SendMessageW(users, WM_SETREDRAW, TRUE, 0);
}

static void show_user(void)
{
    const User *user = workspace_find_user(app.ws, selectedUser);
    ListView_DeleteAllItems(userRoles);
    if (user == NULL) {
        set_text(rolesLabel, "Select a user to see the assigned roles");
        return;
    }
    char text[200];
    snprintf(text, sizeof text, "Roles of %s [%d]", user->name, user->id);
    set_text(rolesLabel, text);
    set_id(userId, user->id);
    set_text(userName, user->name);
    for (const Assignment *a = user->assignments; a != NULL; a = a->next) {
        int row = list_add(userRoles, role_name(a->role), role_id(a->role));
        snprintf(text, sizeof text, "%d", role_id(a->role));
        list_set(userRoles, row, 1, text);
        snprintf(text, sizeof text, "%d", role_depth(a->role));
        list_set(userRoles, row, 2, text);
    }
}

void users_refresh(void)
{
    int chosen = combo_id(assignRole);
    if (workspace_find_user(app.ws, selectedUser) == NULL) {
        const User *first = workspace_users(app.ws);
        selectedUser = 0;
        if (first != NULL) {
            selectedUser = first->id;
        }
    }
    fill_users();
    show_user();
    combo_fill_roles(assignRole, chosen);
}

LRESULT users_notify(NMHDR *header)
{
    if (header->code == LVN_ITEMCHANGED && header->idFrom == ID_USER_LIST) {
        const NMLISTVIEW *change = (const NMLISTVIEW *)header;
        if ((change->uNewState & LVIS_SELECTED) && (int)change->lParam != selectedUser) {
            selectedUser = (int)change->lParam;
            show_user();
        }
    }
    if (header->code == LVN_ITEMCHANGED && header->idFrom == ID_USER_ROLES) {
        const NMLISTVIEW *change = (const NMLISTVIEW *)header;
        if (change->uNewState & LVIS_SELECTED) {
            app_select_role((int)change->lParam);
        }
    }
    return 0;
}

static void add_user(void)
{
    char name[400];
    int id = read_id(userId), previous = selectedUser;
    get_text(userName, name, sizeof name);
    RbStatus status = workspace_add_user(app.ws, id, name);
    if (status == RB_OK) {
        selectedUser = id;
    }
    if (!app_result(status, "User created without any role: every request is denied until a role is assigned.")) {
        selectedUser = previous;
    }
}

static void delete_user(void)
{
    const User *user = workspace_find_user(app.ws, selectedUser);
    char question[200];
    if (user != NULL) {
        snprintf(question, sizeof question, "Delete the user %s [%d] and the corresponding assignments?", user->name, user->id);
    }
    if (user == NULL || app_confirm(question)) {
        app_result(workspace_delete_user(app.ws, selectedUser), "User deleted with the corresponding assignments.");
    }
}

void users_command(int id, int code)
{
    char name[400];
    if (id == ID_USER_FILTER && code == EN_CHANGE) {
        fill_users();
        return;
    }
    if (code != BN_CLICKED) {
        return;
    }
    switch (id) {
    case ID_ADD_USER:
        add_user(); break;
    case ID_RENAME_USER:
        if (read_id(userId) != selectedUser) {
            app_message(MESSAGE_ERROR, "A user ID is permanent. Restore the ID to rename the selected user.");
            break;
        }
        get_text(userName, name, sizeof name);
        app_result(workspace_rename_user(app.ws, selectedUser, name), "User renamed.");
        break;
    case ID_DELETE_USER:
        delete_user(); break;
    case ID_ASSIGN:
        app_result(workspace_assign(app.ws, selectedUser, combo_id(assignRole)), "Role assigned.");
        break;
    case ID_UNASSIGN:
        if (list_selected_data(userRoles) == 0) {
            app_message(MESSAGE_ERROR, "Select one of the assigned roles first.");
        } else {
            app_result(workspace_unassign(app.ws, selectedUser, list_selected_data(userRoles)), "Role removed from this user.");
        }
        break;
    default: break;
    }
}
