#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <wchar.h>

#include "../src/gui/ids.h"

static HWND window;
static PROCESS_INFORMATION process;
static wchar_t outFolder[MAX_PATH];
static int checks, failures;
static wchar_t text[65536];

static void check(int condition, const char *what)
{
    checks++;
    if (!condition) {
        failures++;
        printf("FAILED: %s\n   text read: %ls\n", what, text);
    }
}

typedef struct { int id; HWND found; } Search;

static BOOL CALLBACK match_id(HWND child, LPARAM parameter)
{
    Search *search = (Search *)parameter;
    if (GetDlgCtrlID(child) != search->id) {
        return TRUE;
    }
    search->found = child;
    return FALSE;
}

static HWND control(int id)
{
    Search search = { id, NULL };
    EnumChildWindows(window, match_id, (LPARAM)&search);
    if (search.found == NULL) { printf("FAILED: no control %d\n", id); failures++; }
    return search.found;
}

static const wchar_t *read_text(int id)
{
    text[0] = L'\0';
    SendMessageW(control(id), WM_GETTEXT, 65536, (LPARAM)text);
    return text;
}

static int shows(int id, const wchar_t *expected)
{
    return wcsstr(read_text(id), expected) != NULL;
}

static void type_text(int id, const wchar_t *value)
{
    SendMessageW(control(id), WM_SETTEXT, 0, (LPARAM)value);
}

static void click(int id)
{
    HWND button = control(id);
    check(IsWindowEnabled(button), "the button is enabled");
    SendMessageW(GetParent(button), WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), (LPARAM)button);
}

static void command(int id)
{
    SendMessageW(window, WM_COMMAND, (WPARAM)id, 0);
}

static void choose(int id, const wchar_t *wanted)
{
    HWND combo = control(id);
    int count = (int)SendMessageW(combo, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++) {
        SendMessageW(combo, CB_GETLBTEXT, (WPARAM)i, (LPARAM)text);
        if (wcsstr(text, wanted) == NULL) {
            continue;
        }
        SendMessageW(combo, CB_SETCURSEL, (WPARAM)i, 0);
        SendMessageW(GetParent(combo), WM_COMMAND, MAKEWPARAM(id, CBN_SELCHANGE), (LPARAM)combo);
        return;
    }
    check(0, "the expected line exists in the list");
}

static int list_count(int id)
{
    return (int)SendMessageW(control(id), LVM_GETITEMCOUNT, 0, 0);
}

static const wchar_t *cell(int id, int row, int column)
{
    BYTE *remote = VirtualAllocEx(process.hProcess, NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    LVITEMW item = { .iSubItem = column, .cchTextMax = 1000, .pszText = (wchar_t *)(remote + 512) };
    WriteProcessMemory(process.hProcess, remote, &item, sizeof item, NULL);
    SendMessageW(control(id), LVM_GETITEMTEXTW, (WPARAM)row, (LPARAM)remote);
    ReadProcessMemory(process.hProcess, remote + 512, text, 2000, NULL);
    VirtualFreeEx(process.hProcess, remote, 0, MEM_RELEASE);
    return text;
}

static int find_row(int id, int column, const wchar_t *wanted)
{
    int count = list_count(id);
    for (int row = 0; row < count; row++) {
        if (wcscmp(cell(id, row, column), wanted) == 0) {
            return row;
        }
    }
    return -1;
}

static void select_row(int id, int row)
{
    BYTE *remote = VirtualAllocEx(process.hProcess, NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    LVITEMW item = { .state = LVIS_SELECTED | LVIS_FOCUSED, .stateMask = LVIS_SELECTED | LVIS_FOCUSED };
    WriteProcessMemory(process.hProcess, remote, &item, sizeof item, NULL);
    SendMessageW(control(id), LVM_SETITEMSTATE, (WPARAM)row, (LPARAM)remote);
    VirtualFreeEx(process.hProcess, remote, 0, MEM_RELEASE);
}

typedef struct { DWORD process; HWND skip, found; const wchar_t *className; } WindowSearch;

static BOOL CALLBACK match_window(HWND candidate, LPARAM parameter)
{
    WindowSearch *search = (WindowSearch *)parameter;
    DWORD owner;
    wchar_t name[64];
    GetWindowThreadProcessId(candidate, &owner);
    GetClassNameW(candidate, name, 64);
    if (owner != search->process || !IsWindowVisible(candidate) || wcscmp(name, search->className) != 0) {
        return TRUE;
    }
    search->found = candidate;
    return FALSE;
}

static HWND wait_window(const wchar_t *className)
{
    for (int i = 0; i < 200; i++) {
        WindowSearch search = { process.dwProcessId, NULL, NULL, className };
        EnumWindows(match_window, (LPARAM)&search);
        if (search.found != NULL) {
            return search.found;
        }
        Sleep(50);
    }
    printf("FAILED: no window %ls\n", className);
    failures++;
    return NULL;
}

static void click_later(int id)
{
    HWND button = control(id);
    PostMessageW(GetParent(button), WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), (LPARAM)button);
}

static void wait_closed(HWND dialog)
{
    for (int i = 0; i < 200 && IsWindow(dialog); i++) {
        Sleep(50);
    }
    check(!IsWindow(dialog), "the dialog closed");
    SendMessageW(window, WM_NULL, 0, 0);
    Sleep(150);
    SendMessageW(window, WM_NULL, 0, 0);
}

static void answer(int button)
{
    HWND dialog = wait_window(L"#32770");
    Sleep(100);
    PostMessageW(dialog, WM_COMMAND, (WPARAM)button, 0);
    wait_closed(dialog);
}

static BOOL CALLBACK find_visible_edit(HWND child, LPARAM parameter)
{
    wchar_t name[32];
    int id = GetDlgCtrlID(child);
    GetClassNameW(child, name, 32);
    if (wcscmp(name, L"Edit") != 0 || !IsWindowVisible(child) || (id != 1148 && id != 1001 && id != 1152)) {
        return TRUE;
    }
    *(HWND *)parameter = child;
    return FALSE;
}

static void answer_path(const wchar_t *path)
{
    HWND dialog = wait_window(L"#32770"), edit = NULL;
    for (int i = 0; i < 100 && edit == NULL; i++) {
        Sleep(50);
        EnumChildWindows(dialog, find_visible_edit, (LPARAM)&edit);
    }
    check(edit != NULL, "the file dialog has a name field");
    int exact = 0;
    for (int i = 0; i < 5 && !exact; i++) {
        Sleep(400);
        SendMessageW(edit, EM_SETSEL, 0, -1);
        for (const wchar_t *c = path; *c != L'\0'; c++) {
            SendMessageW(edit, WM_CHAR, *c, 1);
        }
        SendMessageW(edit, WM_GETTEXT, 65536, (LPARAM)text);
        exact = wcscmp(text, path) == 0;
    }
    check(exact, "the path is typed in the dialog");
    HWND button;
    if (exact) {
        button = GetDlgItem(dialog, IDOK);
    } else {
        button = GetDlgItem(dialog, IDCANCEL);
    }
    if (button != NULL) {
        PostMessageW(button, BM_CLICK, 0, 0);
    } else {
        PostMessageW(dialog, WM_COMMAND, exact ? IDOK : IDCANCEL, 0);
    }
    wait_closed(dialog);
}

static void out_path(wchar_t *path, const wchar_t *name)
{
    swprintf(path, MAX_PATH, L"%ls\\%ls", outFolder, name);
}

static void screenshot(const wchar_t *name)
{
    wchar_t path[MAX_PATH];
    RECT box;
    UpdateWindow(window);
    Sleep(120);
    GetWindowRect(window, &box);
    int width = box.right - box.left, height = box.bottom - box.top;
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    BITMAPINFOHEADER info = { .biSize = sizeof info, .biWidth = width, .biHeight = -height, .biPlanes = 1, .biBitCount = 32 };
    void *pixels = NULL;
    HBITMAP bitmap = CreateDIBSection(dc, (BITMAPINFO *)&info, DIB_RGB_COLORS, &pixels, NULL, 0);
    HGDIOBJ old = SelectObject(dc, bitmap);
    PrintWindow(window, dc, 2);
    BITMAPFILEHEADER header = { .bfType = 0x4D42, .bfOffBits = sizeof header + sizeof info };
    DWORD size = (DWORD)(width * height * 4);
    header.bfSize = header.bfOffBits + size;
    out_path(path, name);
    FILE *file = _wfopen(path, L"wb");
    if (file != NULL) {
        fwrite(&header, sizeof header, 1, file);
        fwrite(&info, sizeof info, 1, file);
        fwrite(pixels, 1, size, file);
        fclose(file);
    }
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
}

static void start_program(const wchar_t *exe, const wchar_t *argument)
{
    wchar_t line[2 * MAX_PATH + 10];
    STARTUPINFOW startup = { .cb = sizeof startup, .dwFlags = STARTF_USESHOWWINDOW, .wShowWindow = SW_SHOWNOACTIVATE };
    if (argument != NULL) {
        swprintf(line, 2 * MAX_PATH + 10, L"\"%ls\" \"%ls\"", exe, argument);
    } else {
        swprintf(line, 2 * MAX_PATH + 10, L"\"%ls\"", exe);
    }
    if (!CreateProcessW(exe, line, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) {
        printf("FAILED: cannot start the program\n");
        exit(1);
    }
    WaitForInputIdle(process.hProcess, 10000);
    window = wait_window(RB_MAIN_CLASS);
    if (window == NULL) { TerminateProcess(process.hProcess, 1); exit(1); }
}

static void stop_program(int discard)
{
    DWORD code = 1;
    PostMessageW(window, WM_CLOSE, 0, 0);
    if (discard) {
        answer(IDNO);
    }
    WaitForSingleObject(process.hProcess, 10000);
    GetExitCodeProcess(process.hProcess, &code);
    check(code == 0, "the program closes normally");
    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);
}

static void find_role(const wchar_t *what)
{
    type_text(ID_SEARCH, what); click(ID_FIND);
}

static int decide(const wchar_t *user, const wchar_t *resource, const wchar_t *action, const wchar_t *decision)
{
    choose(ID_AUTH_USER, user);
    choose(ID_AUTH_RESOURCE, resource);
    choose(ID_AUTH_ACTION, action);
    click(ID_CHECK);
    return wcscmp(read_text(ID_DECISION), decision) == 0;
}

static void test_first_screen(void)
{
    check(shows(ID_ROLE_TITLE, L"Org [40]"), "the demo is loaded with the root selected");
    check(SendMessageW(control(ID_TREE), TVM_GETCOUNT, 0, 0) == 5, "the hierarchy shows five roles");
    check(shows(ID_ROLE_FACTS, L"Degree: 3") && shows(ID_ROLE_FACTS, L"Hierarchy height: 3"), "degree and height of Org");
    find_role(L"jun");
    check(shows(ID_ROLE_TITLE, L"Junior [20]"), "search by name selects Junior");
    check(shows(ID_ROLE_FACTS, L"Org [40] > Engineering [70] > Junior [20]"), "path of Junior");
    check(shows(ID_ROLE_FACTS, L"Depth: 2") && shows(ID_ROLE_FACTS, L"Assigned users: 2: Aya, Lina"), "depth and users of Junior");
    check(list_count(ID_ROLE_RIGHTS) == 3, "Junior has three effective rights");
    screenshot(L"role_tree.bmp");
    find_role(L"40");
    check(shows(ID_ROLE_TITLE, L"Org [40]"), "search by ID");
    find_role(L"nobody");
    check(shows(ID_MESSAGE, L"No role matches"), "failed search is explained");
    click(ID_DFS_ROOT);
    check(shows(ID_DFS_TEXT, L"Preorder: 40, 70, 20, 10, 50     (5 calls"), "DFS from the root");
    Sleep(1150);
    screenshot(L"dfs.bmp");
    find_role(L"70");
    click(ID_DFS_ROLE);
    check(shows(ID_DFS_TEXT, L"Preorder: 70, 20     (2 calls"), "DFS from Engineering");
}

static void test_authorization(void)
{
    command(CMD_PAGE_FIRST + 3);
    check(decide(L"Aya", L"Repo", L"Read", L"GRANTED"), "Aya reads Repo");
    check(shows(ID_EXPLANATION, L"Granted. Aya is assigned to Junior. Engineering grants Read on Repo. Junior inherits this permission from Engineering."), "sentence for Aya");
    screenshot(L"authorization_aya.bmp");
    check(decide(L"Lina", L"Handbook", L"Read", L"GRANTED"), "Lina reads Handbook");
    check(shows(ID_EXPLANATION, L"5 role visits"), "Lina: five visits on two paths");
    screenshot(L"authorization_lina.bmp");
    check(decide(L"Omar", L"Repo", L"Write", L"DENIED"), "Omar cannot write");
    check(shows(ID_EXPLANATION, L"NO_GRANT") || shows(ID_EXPLANATION, L"NO_MATCH") || shows(ID_EXPLANATION, L"Reason:"), "reason of the denial");
    screenshot(L"authorization_denied.bmp");
    check(decide(L"Noor", L"Handbook", L"Read", L"DENIED"), "Noor has no role");
    type_text(ID_AUTH_RESOURCE, L"999");
    click(ID_CHECK);
    check(wcscmp(read_text(ID_DECISION), L"DENIED") == 0 && shows(ID_EXPLANATION, L"999"), "unknown resource is denied and named");
    type_text(ID_AUTH_RESOURCE, L"abc");
    click(ID_CHECK);
    check(shows(ID_MESSAGE, L"Choose a value") &&
          read_text(ID_DECISION)[0] == 0 && read_text(ID_EXPLANATION)[0] == 0,
          "invalid input clears the previous decision and explanation");
    click(ID_RUN_BATCH);
    check(shows(ID_BATCH_SUMMARY, L"36 requests processed in FIFO order: 12 granted, 24 denied"), "batch of 36 requests");
    check(list_count(ID_REQUEST_LIST) == 36 && wcscmp(cell(ID_REQUEST_LIST, 0, 4), L"GRANTED") == 0, "batch lines");
    select_row(ID_REQUEST_LIST, 16);
    check(shows(ID_EXPLANATION, L"Lina"), "selecting a line explains it");
    choose(ID_AUTH_USER, L"Aya"); choose(ID_AUTH_RESOURCE, L"Repo"); choose(ID_AUTH_ACTION, L"Read");
    click(ID_ADD_REQUEST);
    check(list_count(ID_REQUEST_LIST) == 37, "request stored");
    select_row(ID_REQUEST_LIST, 36);
    click(ID_DELETE_REQUEST);
    check(list_count(ID_REQUEST_LIST) == 36, "request deleted");
    click_later(ID_EXPORT_RESULTS);
    wchar_t path[MAX_PATH];
    out_path(path, L"results.csv");
    answer_path(path);
    check(shows(ID_MESSAGE, L"Results exported") && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES, "results exported");
}

static void test_role_changes(void)
{
    command(CMD_PAGE_FIRST);
    find_role(L"20");
    choose(ID_MOVE_PARENT, L"Sales [50]");
    click(ID_MOVE_ROLE);
    check(shows(ID_ROLE_FACTS, L"Org [40] > Sales [50] > Junior [20]"), "Junior moved, still selected");
    click(ID_DFS_ROOT);
    check(shows(ID_DFS_TEXT, L"Preorder: 40, 70, 10, 50, 20"), "DFS after the move");
    screenshot(L"junior_moved.bmp");
    check(decide(L"Aya", L"Repo", L"Read", L"DENIED"), "Aya lost Repo Read");
    check(decide(L"Aya", L"Repo", L"Write", L"GRANTED"), "Aya kept Repo Write");
    choose(ID_MOVE_PARENT, L"Engineering [70]");
    click(ID_MOVE_ROLE);
    check(decide(L"Aya", L"Repo", L"Read", L"GRANTED"), "Repo Read restored");
    find_role(L"70");
    choose(ID_MOVE_PARENT, L"Junior [20]");
    click(ID_MOVE_ROLE);
    check(shows(ID_MESSAGE, L"cycle") || shows(ID_MESSAGE, L"descendant"), "the cycle is refused and explained");
    check(shows(ID_ROLE_FACTS, L"Org [40] > Engineering [70]"), "Engineering did not move");
    screenshot(L"cycle_refused.bmp");
    click(ID_DELETE_ROLE);
    check(shows(ID_ROLE_TITLE, L"Engineering [70]") && !shows(ID_MESSAGE, L"deleted with"), "a role with children is not deleted");

    type_text(ID_NEW_ROLE_ID, L"20");
    type_text(ID_NEW_ROLE_NAME, L"Copy");
    click(ID_CREATE_ROLE);
    check(SendMessageW(control(ID_TREE), TVM_GETCOUNT, 0, 0) == 5, "duplicate ID refused");
    type_text(ID_NEW_ROLE_ID, L"90");
    type_text(ID_NEW_ROLE_NAME, L"\x00C9quipe, \"A\"");
    choose(ID_NEW_ROLE_PARENT, L"Sales [50]");
    click(ID_CREATE_ROLE);
    check(shows(ID_ROLE_TITLE, L"\x00C9quipe, \"A\" [90]"), "role created and selected");
    type_text(ID_RENAME_TEXT, L"Interns");
    click(ID_RENAME_ROLE);
    check(shows(ID_ROLE_TITLE, L"Interns [90]"), "role renamed");
    type_text(ID_RENAME_TEXT, L"");
    click(ID_RENAME_ROLE);
    check(shows(ID_ROLE_TITLE, L"Interns [90]"), "empty name refused");
    click_later(ID_DELETE_ROLE);
    answer(IDNO);
    check(shows(ID_ROLE_TITLE, L"Interns [90]"), "deletion cancelled");
    click_later(ID_DELETE_ROLE);
    answer(IDYES);
    check(SendMessageW(control(ID_TREE), TVM_GETCOUNT, 0, 0) == 5, "leaf deleted");
}

static void test_users(void)
{
    command(CMD_PAGE_FIRST + 1);
    check(list_count(ID_USER_LIST) == 6, "six users");
    select_row(ID_USER_LIST, find_row(ID_USER_LIST, 1, L"Lina"));
    check(list_count(ID_USER_ROLES) == 2, "Lina has two roles");
    screenshot(L"users.bmp");
    select_row(ID_USER_ROLES, find_row(ID_USER_ROLES, 0, L"Audit"));
    click(ID_UNASSIGN);
    check(list_count(ID_USER_ROLES) == 1, "Audit removed from Lina");
    check(decide(L"Lina", L"Logs", L"Read", L"DENIED"), "Lina lost Logs Read");
    check(decide(L"Lina", L"Repo", L"Read", L"GRANTED"), "Lina kept Repo Read through Junior");
    choose(ID_ASSIGN_ROLE, L"Audit [10]");
    click(ID_ASSIGN);
    check(list_count(ID_USER_ROLES) == 2, "Audit assigned again");
    click(ID_ASSIGN);
    check(list_count(ID_USER_ROLES) == 2 && !shows(ID_MESSAGE, L"Role assigned."), "duplicate assignment refused");
    type_text(ID_USER_ID, L"7");
    type_text(ID_USER_NAME, L"Zed");
    click(ID_ADD_USER);
    check(list_count(ID_USER_LIST) == 7, "user added");
    type_text(ID_USER_NAME, L"Zoe");
    click(ID_RENAME_USER);
    check(find_row(ID_USER_LIST, 1, L"Zoe") >= 0, "user renamed");
    type_text(ID_USER_FILTER, L"zo");
    check(list_count(ID_USER_LIST) == 1, "filter");
    type_text(ID_USER_FILTER, L"");
    click_later(ID_DELETE_USER);
    answer(IDYES);
    check(list_count(ID_USER_LIST) == 6, "user deleted");
}

static void press(int id, WPARAM key)
{
    SendMessageW(control(id), WM_KEYDOWN, key, 0);
}

static void test_matrix(void)
{
    command(CMD_PAGE_FIRST + 2);
    find_role(L"20");
    press(ID_MATRIX, VK_LEFT); press(ID_MATRIX, VK_LEFT); press(ID_MATRIX, VK_LEFT);
    press(ID_MATRIX, VK_LEFT); press(ID_MATRIX, VK_LEFT);
    check(shows(ID_CELL_TEXT, L"INHERITED from Engineering [70]"), "Junior / Repo Read is inherited");
    press(ID_MATRIX, VK_SPACE);
    check(shows(ID_CELL_TEXT, L"BOTH"), "Space adds a direct grant: Both");
    screenshot(L"matrix.bmp");
    check(decide(L"Aya", L"Repo", L"Read", L"GRANTED") && shows(ID_EXPLANATION, L"Engineering"), "both sources in the decision");
    click(ID_REVOKE);
    check(shows(ID_CELL_TEXT, L"INHERITED from Engineering [70]"), "the inherited right remains");
    check(!IsWindowEnabled(control(ID_REVOKE)), "an inherited right cannot be revoked here");
    press(ID_MATRIX, VK_RIGHT);
    check(shows(ID_CELL_TEXT, L"DIRECT"), "Junior / Repo Write is direct");
    press(ID_MATRIX, VK_HOME);
    check(shows(ID_CELL_TEXT, L"Org [40]") && shows(ID_CELL_TEXT, L"NO GRANT"), "Org / Repo Write: no grant");
    LPARAM point = MAKELPARAM(MulDiv(250, GetDpiForWindow(window), 96), MulDiv(46 + 26 + 10, GetDpiForWindow(window), 96));
    SendMessageW(control(ID_MATRIX), WM_LBUTTONDOWN, MK_LBUTTON, point);
    check(shows(ID_CELL_TEXT, L"Engineering [70]  -  Read on Repo"), "mouse selection of a cell");
    click(ID_REVOKE);
    check(decide(L"Aya", L"Repo", L"Read", L"DENIED"), "revoking the source removes the inherited right");
    click(ID_GRANT);
    check(decide(L"Aya", L"Repo", L"Read", L"GRANTED"), "granting it again restores the right");

    type_text(ID_ITEM_ID, L"8");
    type_text(ID_ITEM_NAME, L"Wiki");
    click(ID_ADD_ITEM);
    check(list_count(ID_ITEM_LIST) == 4, "resource added");
    select_row(ID_ITEM_LIST, find_row(ID_ITEM_LIST, 1, L"Wiki"));
    type_text(ID_ITEM_NAME, L"Portal");
    click(ID_RENAME_ITEM);
    check(find_row(ID_ITEM_LIST, 1, L"Portal") >= 0, "resource renamed");
    select_row(ID_ITEM_LIST, find_row(ID_ITEM_LIST, 1, L"Portal"));
    click(ID_DELETE_ITEM);
    check(list_count(ID_ITEM_LIST) == 3, "resource deleted");
    select_row(ID_ITEM_LIST, find_row(ID_ITEM_LIST, 1, L"Repo"));
    click(ID_DELETE_ITEM);
    check(list_count(ID_ITEM_LIST) == 3, "a resource used by a grant is kept");
    choose(ID_ITEM_KIND, L"Actions");
    check(list_count(ID_ITEM_LIST) == 2, "catalogue of actions");
    type_text(ID_ITEM_NAME, L"Approve");
    click(ID_ADD_ITEM);
    check(list_count(ID_ITEM_LIST) == 3, "action added");
    select_row(ID_ITEM_LIST, find_row(ID_ITEM_LIST, 1, L"Approve"));
    click(ID_DELETE_ITEM);
    choose(ID_ITEM_KIND, L"Resources");
}

static void test_files(const wchar_t *exe, const wchar_t *inputs, const wchar_t *variants)
{
    wchar_t file[MAX_PATH], folder[MAX_PATH], table[MAX_PATH], path[MAX_PATH];
    command(CMD_PAGE_FIRST + 4);
    find_role(L"20");
    choose(ID_MOVE_PARENT, L"Sales [50]");
    click(ID_MOVE_ROLE);
    screenshot(L"workspace.bmp");
    out_path(file, L"saved.rbac");
    click_later(CMD_SAVE_AS);
    answer_path(file);
    check(shows(ID_MESSAGE, L"Workspace saved"), "workspace saved");
    stop_program(0);
    start_program(exe, file);
    find_role(L"20");
    check(shows(ID_ROLE_FACTS, L"Sales [50] > Junior [20]"), "the change survives a restart");
    click(CMD_DEMO);
    find_role(L"20");
    check(shows(ID_ROLE_FACTS, L"Engineering [70] > Junior [20]"), "the demo copy is intact");
    click_later(CMD_OPEN);
    answer_path(file);
    find_role(L"20");
    check(shows(ID_ROLE_FACTS, L"Sales [50] > Junior [20]"), "reopened with the dialog");

    out_path(folder, L"csv");
    CreateDirectoryW(folder, NULL);
    click_later(CMD_EXPORT_FOLDER);
    answer_path(folder);
    check(shows(ID_MESSAGE, L"Seven CSV files exported"), "CSV folder exported");
    choose(ID_WS_TABLE, L"roles.csv");
    out_path(table, L"one_table.csv");
    click_later(CMD_EXPORT_TABLE);
    answer_path(table);
    check(shows(ID_MESSAGE, L"Table exported"), "one table exported");
    swprintf(path, MAX_PATH, L"%ls\\Demo\\roles.csv", inputs);
    click_later(CMD_IMPORT_TABLE);
    answer_path(path);
    find_role(L"20");
    check(shows(ID_ROLE_FACTS, L"Engineering [70] > Junior [20]"), "one table imported");
    swprintf(path, MAX_PATH, L"%ls\\cycle.csv", variants);
    click_later(CMD_IMPORT_TABLE);
    answer_path(path);
    check(shows(ID_MESSAGE, L"Refused:") && shows(ID_MESSAGE, L"unchanged"), "invalid import refused");
    screenshot(L"import_refused.bmp");
    check(SendMessageW(control(ID_TREE), TVM_GETCOUNT, 0, 0) == 5, "the workspace is unchanged");

    click_later(CMD_NEW);
    answer(IDNO);
    check(shows(ID_ROLE_TITLE, L"Organization [1]"), "new workspace");
    swprintf(path, MAX_PATH, L"%ls\\N150", inputs);
    click_later(CMD_IMPORT_FOLDER);
    answer_path(path);
    check(shows(ID_WS_SUMMARY, L"Roles: 150") && shows(ID_WS_SUMMARY, L"Users: 1000"), "N150 imported");
    click(ID_RUN_BATCH);
    check(shows(ID_BATCH_SUMMARY, L"2000 requests processed in FIFO order: 1279 granted, 721 denied"), "N150 batch");
}

static void test_large_matrix_and_resize(void)
{
    SCROLLINFO info = { .cbSize = sizeof info, .fMask = SIF_ALL };
    command(CMD_PAGE_FIRST + 2);
    GetScrollInfo(control(ID_MATRIX), SB_VERT, &info);
    check(info.nMax == 149 && (int)info.nPage < 150, "vertical range of 150 roles");
    press(ID_MATRIX, VK_END);
    for (int i = 0; i < 60; i++) {
        press(ID_MATRIX, VK_RIGHT);
    }
    GetScrollInfo(control(ID_MATRIX), SB_VERT, &info);
    check(info.nPos + (int)info.nPage == 150, "End reaches the last role");
    screenshot(L"matrix_150.bmp");
    SendMessageW(control(ID_MATRIX), WM_VSCROLL, SB_TOP, 0);
    GetScrollInfo(control(ID_MATRIX), SB_VERT, &info);
    check(info.nPos == 0, "scroll back to the first role");
    SetWindowPos(window, NULL, 0, 0, 100, 100, SWP_NOZORDER | SWP_NOACTIVATE);
    for (int page = 0; page < 5; page++) {
        wchar_t name[40];
        command(CMD_PAGE_FIRST + page);
        swprintf(name, 40, L"small_%d.bmp", page + 1);
        screenshot(name);
    }
    ShowWindow(window, SW_SHOWMAXIMIZED);
    command(CMD_PAGE_FIRST + 3);
    screenshot(L"large_4.bmp");
    ShowWindow(window, SW_SHOWNOACTIVATE);
}

static void test_keyboard(void)
{
    DWORD thread = GetWindowThreadProcessId(window, NULL);
    GUITHREADINFO info = { .cbSize = sizeof info };
    BYTE keys[256] = { 0 };
    command(CMD_PAGE_FIRST + 1);
    AttachThreadInput(GetCurrentThreadId(), thread, TRUE);
    SetFocus(control(ID_USER_ID));
    PostMessageW(control(ID_USER_ID), WM_KEYDOWN, VK_TAB, 0);
    Sleep(200);
    GetGUIThreadInfo(thread, &info);
    check(info.hwndFocus == control(ID_USER_NAME), "Tab moves to the next field");
    keys[VK_CONTROL] = 0x80;
    SetKeyboardState(keys);
    PostMessageW(window, WM_KEYDOWN, '4', 0);
    Sleep(200);
    check(IsWindowVisible(control(ID_CHECK)), "Ctrl+4 shows the authorization page");
    keys[VK_CONTROL] = 0;
    SetKeyboardState(keys);
    AttachThreadInput(GetCurrentThreadId(), thread, FALSE);
}

int wmain(int count, wchar_t **arguments)
{
    if (count != 6) { printf("usage: gui_test <exe> <Inputs> <Variants> <output folder> <screens|files>\n"); return 2; }
    SetProcessDPIAware();
    setvbuf(stdout, NULL, _IONBF, 0);
    wcscpy(outFolder, arguments[4]);
    start_program(arguments[1], NULL);
    if (wcscmp(arguments[5], L"screens") == 0) {
        test_first_screen();
        test_authorization();
        test_role_changes();
        test_users();
        test_matrix();
        test_keyboard();
    } else {
        test_files(arguments[1], arguments[2], arguments[3]);
        test_large_matrix_and_resize();
    }
    stop_program(1);
    printf("gui: %d checks, %d failed\n", checks, failures);
    if (failures == 0) {
        return 0;
    }
    return 1;
}
