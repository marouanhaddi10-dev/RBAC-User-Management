#include "app.h"

#include <stdio.h>
#include <windowsx.h>

enum { ROW_HEADER = 200, COLUMN_WIDTH = 92, ROW_HEIGHT = 26, COLUMN_HEADER = 46 };

static HWND matrix, cellText, grantButton, revokeButton;
static HWND kindCombo, itemList, itemId, itemName, addButton, renameButton, deleteButton, itemLabel;

static const Role *rows[RB_MAX_ROLES];
static int rowDepths[RB_MAX_ROLES];
static int rowCount, columnCount, resourceCount, actionCount;
static const Item *resourceItems[RB_MAX_CATALOG], *actionItems[RB_MAX_CATALOG];
static int selectedRow, selectedColumn, firstRow, firstColumn;

static const Item *column_resource(int column)
{
    return resourceItems[column / actionCount];
}
static const Item *column_action(int column)
{
    return actionItems[column % actionCount];
}

static int visible_rows(void)
{
    RECT client;
    GetClientRect(matrix, &client);
    int count = (client.bottom - S(COLUMN_HEADER)) / S(ROW_HEIGHT);
    if (count > 0) {
        return count;
    }
    return 1;
}

static int visible_columns(void)
{
    RECT client;
    GetClientRect(matrix, &client);
    int count = (client.right - S(ROW_HEADER)) / S(COLUMN_WIDTH);
    if (count > 0) {
        return count;
    }
    return 1;
}

static int limit(int value, int low, int high)
{
    if (value > high) {
        value = high;
    }
    if (value < low) {
        return low;
    }
    return value;
}

static void update_scroll(void)
{
    firstRow = limit(firstRow, 0, rowCount - visible_rows());
    firstColumn = limit(firstColumn, 0, columnCount - visible_columns());
    SCROLLINFO info = { .cbSize = sizeof info, .fMask = SIF_ALL | SIF_DISABLENOSCROLL };
    info.nMax = rowCount - 1;
    info.nPage = (UINT)visible_rows();
    info.nPos = firstRow;
    SetScrollInfo(matrix, SB_VERT, &info, TRUE);
    info.nMax = columnCount - 1;
    info.nPage = (UINT)visible_columns();
    info.nPos = firstColumn;
    SetScrollInfo(matrix, SB_HORZ, &info, TRUE);
    InvalidateRect(matrix, NULL, FALSE);
}

static void show_selection(void)
{
    if (selectedRow < firstRow) {
        firstRow = selectedRow;
    }
    if (selectedRow >= firstRow + visible_rows()) {
        firstRow = selectedRow - visible_rows() + 1;
    }
    if (selectedColumn < firstColumn) {
        firstColumn = selectedColumn;
    }
    if (selectedColumn >= firstColumn + visible_columns()) {
        firstColumn = selectedColumn - visible_columns() + 1;
    }
    update_scroll();
}

static int scrolled_position(int bar, int request, int current, int page)
{
    SCROLLINFO info = { .cbSize = sizeof info, .fMask = SIF_TRACKPOS };
    switch (request) {
    case SB_LINEUP:
        return current - 1;
    case SB_LINEDOWN:
        return current + 1;
    case SB_PAGEUP:
        return current - page;
    case SB_PAGEDOWN:
        return current + page;
    case SB_TOP:
        return 0;
    case SB_BOTTOM:
        return RB_MAX_ROLES;
    case SB_THUMBTRACK:
        GetScrollInfo(matrix, bar, &info);
        return info.nTrackPos;
    default: return current;
    }
}

static void draw_cell(HDC dc, RECT box, const wchar_t *text, COLORREF back, COLORREF front, UINT format)
{
    HBRUSH brush = CreateSolidBrush(back);
    FillRect(dc, &box, brush);
    DeleteObject(brush);
    HBRUSH line = CreateSolidBrush(RGB(215, 220, 228));
    FrameRect(dc, &(RECT){ box.left - 1, box.top - 1, box.right, box.bottom }, line);
    DeleteObject(line);
    SetTextColor(dc, front);
    InflateRect(&box, -S(6), -S(2));
    DrawTextW(dc, text, -1, &box, format | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static void draw_grant(HDC dc, RECT box, int row, int column)
{
    static const wchar_t *const TEXT[] = { L"No grant", L"Direct", L"Inherited", L"Both" };
    static const COLORREF BACK[] = { RGB(255, 255, 255), RGB(37, 104, 190), RGB(188, 235, 200), RGB(106, 76, 190) };
    static const COLORREF FRONT[] = { RGB(130, 130, 130), RGB(255, 255, 255), RGB(0, 70, 25), RGB(255, 255, 255) };
    GrantState state = role_grant_state(rows[row], column_resource(column)->id, column_action(column)->id, NULL);
    draw_cell(dc, box, TEXT[state], BACK[state], FRONT[state], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (row == selectedRow && column == selectedColumn) {
        HBRUSH frame;
        if (GetFocus() == matrix) {
            frame = CreateSolidBrush(RGB(230, 90, 0));
        } else {
            frame = CreateSolidBrush(RGB(90, 90, 90));
        }
        for (int i = 0; i < S(2); i++) {
            FrameRect(dc, &box, frame);
            InflateRect(&box, -1, -1);
        }
        DeleteObject(frame);
    }
}

static void draw_column_headers(HDC dc, int width)
{
    SelectObject(dc, app.boldFont);
    for (int c = firstColumn; c < columnCount && S(ROW_HEADER) + (c - firstColumn) * S(COLUMN_WIDTH) < width; c++) {
        char text[200];
        int x = S(ROW_HEADER) + (c - firstColumn) * S(COLUMN_WIDTH);
        snprintf(text, sizeof text, "%s\n%s", column_resource(c)->name, column_action(c)->name);
        draw_cell(dc, (RECT){ x, 0, x + S(COLUMN_WIDTH), S(COLUMN_HEADER) }, wide(text), RGB(233, 238, 246), RGB(30, 40, 60), DT_CENTER);
    }
    draw_cell(dc, (RECT){ 0, 0, S(ROW_HEADER), S(COLUMN_HEADER) }, L"Role (DFS order)\nresource / action", RGB(233, 238, 246), RGB(30, 40, 60), DT_LEFT);
    SelectObject(dc, app.font);
}

static void draw_rows(HDC dc, int width, int height)
{
    for (int r = firstRow; r < rowCount; r++) {
        int y = S(COLUMN_HEADER) + (r - firstRow) * S(ROW_HEIGHT);
        if (y >= height) {
            break;
        }
        for (int c = firstColumn; c < columnCount; c++) {
            int x = S(ROW_HEADER) + (c - firstColumn) * S(COLUMN_WIDTH);
            if (x >= width) {
                break;
            }
            draw_grant(dc, (RECT){ x, y, x + S(COLUMN_WIDTH), y + S(ROW_HEIGHT) }, r, c);
        }
        StrBuf label;
        strbuf_init(&label);
        for (int d = 0; d < rowDepths[r] && d < 8; d++) {
            strbuf_append(&label, "   ");
        }
        append_role_label(&label, rows[r]);
        draw_cell(dc, (RECT){ 0, y, S(ROW_HEADER), y + S(ROW_HEIGHT) }, wide(strbuf_text(&label)),
                  r == selectedRow ? RGB(255, 236, 205) : RGB(246, 248, 251), RGB(30, 40, 60), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        strbuf_free(&label);
    }
}

static void paint_matrix(void)
{
    PAINTSTRUCT paint;
    RECT client;
    HDC screen = BeginPaint(matrix, &paint);
    GetClientRect(matrix, &client);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, client.right, client.bottom);
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap), oldFont = SelectObject(dc, app.font);
    FillRect(dc, &client, GetStockObject(WHITE_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    if (columnCount > 0) {
        draw_rows(dc, client.right, client.bottom);
        draw_column_headers(dc, client.right);
    } else {
        TextOutW(dc, S(10), S(10), L"Add at least one resource and one action to see the matrix.", 59);
    }
    BitBlt(screen, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, oldFont);
    SelectObject(dc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
    EndPaint(matrix, &paint);
}

static void append_cell_reason(StrBuf *text, GrantState state, const Role *source)
{
    switch (state) {
    case GRANT_NONE:
        strbuf_append(text, "NO GRANT. Neither this role nor any ancestor grants this pair."); break;
    case GRANT_DIRECT:
        strbuf_append(text, "DIRECT. The grant is stored on this role. Revoking it removes the right."); break;
    case GRANT_INHERITED:
        strbuf_append(text, "INHERITED from ");
        append_role_label(text, source);
        strbuf_append(text, ". It can only be revoked at its source.");
        break;
    case GRANT_BOTH:
        strbuf_append(text, "BOTH. After revoking the direct grant, the right remains because it is also inherited from ");
        append_role_label(text, source);
        strbuf_append(text, ".");
        break;
    }
}

static void show_cell(void)
{
    bool valid = columnCount > 0;
    GrantState state = GRANT_NONE;
    StrBuf text;
    strbuf_init(&text);
    if (valid) {
        const Role *role = rows[selectedRow], *source = NULL;
        const Item *resource = column_resource(selectedColumn), *action = column_action(selectedColumn);
        state = role_grant_state(role, resource->id, action->id, &source);
        append_role_label(&text, role);
        strbuf_append(&text, "  -  ");
        strbuf_append(&text, action->name);
        strbuf_append(&text, " on ");
        strbuf_append(&text, resource->name);
        strbuf_append(&text, "\r\n");
        append_cell_reason(&text, state, source);
    }
    set_text(cellText, strbuf_text(&text));
    strbuf_free(&text);
    EnableWindow(grantButton, valid && (state == GRANT_NONE || state == GRANT_INHERITED));
    EnableWindow(revokeButton, valid && (state == GRANT_DIRECT || state == GRANT_BOTH));
}

static void select_cell(int row, int column)
{
    selectedRow = limit(row, 0, rowCount - 1);
    selectedColumn = limit(column, 0, columnCount - 1);
    app_select_role(role_id(rows[selectedRow]));
}

static void change_grant(bool grant)
{
    if (columnCount == 0) {
        return;
    }
    int role = role_id(rows[selectedRow]), resource = column_resource(selectedColumn)->id, action = column_action(selectedColumn)->id;
    if (grant) {
        app_result(workspace_grant(app.ws, role, resource, action), "Direct grant added. Every descendant inherits it.");
    } else {
        app_result(workspace_revoke(app.ws, role, resource, action), "Direct grant revoked. An inherited grant, if any, remains.");
    }
}

static void handle_key(WPARAM key)
{
    int page = visible_rows() - 1;
    if (columnCount == 0) {
        return;
    }
    switch (key) {
    case VK_UP:
        select_cell(selectedRow - 1, selectedColumn); break;
    case VK_DOWN:
        select_cell(selectedRow + 1, selectedColumn); break;
    case VK_LEFT:
        select_cell(selectedRow, selectedColumn - 1); break;
    case VK_RIGHT:
        select_cell(selectedRow, selectedColumn + 1); break;
    case VK_PRIOR:
        select_cell(selectedRow - page, selectedColumn); break;
    case VK_NEXT:
        select_cell(selectedRow + page, selectedColumn); break;
    case VK_HOME:
        select_cell(0, selectedColumn); break;
    case VK_END:
        select_cell(rowCount - 1, selectedColumn); break;
    case VK_SPACE:
        change_grant(!role_grants(rows[selectedRow], column_resource(selectedColumn)->id, column_action(selectedColumn)->id, NULL));
        break;
    default: break;
    }
}

static void handle_click(int x, int y)
{
    SetFocus(matrix);
    int row = firstRow + (y - S(COLUMN_HEADER)) / S(ROW_HEIGHT);
    int column;
    if (x < S(ROW_HEADER)) {
        column = selectedColumn;
    } else {
        column = firstColumn + (x - S(ROW_HEADER)) / S(COLUMN_WIDTH);
    }
    if (y >= S(COLUMN_HEADER) && row < rowCount && column < columnCount) {
        select_cell(row, column);
    }
}

static LRESULT CALLBACK matrix_proc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_PAINT:
        paint_matrix(); return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        if (matrix != NULL) {
            update_scroll();
        }
        return 0;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        InvalidateRect(window, NULL, FALSE); return 0;
    case WM_KEYDOWN:
        handle_key(wParam); return 0;
    case WM_LBUTTONDOWN:
        handle_click(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)); return 0;
    case WM_VSCROLL:
        firstRow = scrolled_position(SB_VERT, LOWORD(wParam), firstRow, visible_rows());
        update_scroll();
        return 0;
    case WM_HSCROLL:
        firstColumn = scrolled_position(SB_HORZ, LOWORD(wParam), firstColumn, visible_columns());
        update_scroll();
        return 0;
    case WM_MOUSEWHEEL:
        if (GetKeyState(VK_SHIFT) < 0) {
            firstColumn -= GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
        } else {
            firstRow -= 3 * GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
        }
        update_scroll();
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void permissions_create(HWND page)
{
    WNDCLASSEXW class = { .cbSize = sizeof class, .lpfnWndProc = matrix_proc, .hInstance = app.instance };
    class.hCursor = LoadCursorW(NULL, IDC_ARROW);
    class.lpszClassName = L"RbacStudioMatrix";
    RegisterClassExW(&class);
    matrix = make_control(page, L"RbacStudioMatrix", L"Permission matrix", WS_TABSTOP | WS_BORDER | WS_VSCROLL | WS_HSCROLL, ID_MATRIX);
    cellText = make_control(page, L"STATIC", L"", SS_NOPREFIX, ID_CELL_TEXT);
    grantButton = make_button(page, L"&Grant directly", ID_GRANT);
    revokeButton = make_button(page, L"Re&voke direct grant", ID_REVOKE);
    itemLabel = make_label(page, L"Catalogue");
    kindCombo = make_combo(page, ID_ITEM_KIND, false);
    combo_add(kindCombo, "Resources", 1);
    combo_add(kindCombo, "Actions", 2);
    combo_select_id(kindCombo, 1);
    itemList = make_list(page, ID_ITEM_LIST);
    list_column(itemList, 0, L"ID", 60);
    list_column(itemList, 1, L"Name", 200);
    itemId = make_edit(page, L"ID", ID_ITEM_ID);
    itemName = make_edit(page, L"Name", ID_ITEM_NAME);
    addButton = make_button(page, L"&Add", ID_ADD_ITEM);
    renameButton = make_button(page, L"&Rename", ID_RENAME_ITEM);
    deleteButton = make_button(page, L"&Delete", ID_DELETE_ITEM);
}

void permissions_layout(int width, int height)
{
    int catalogue = height - 130, x = 330;
    place(matrix, 10, 10, width - 20, catalogue - 90);
    place(cellText, 10, catalogue - 72, width - 330, 64);
    place(grantButton, width - 310, catalogue - 70, 140, 28);
    place(revokeButton, width - 164, catalogue - 70, 154, 28);
    place(itemList, 10, catalogue, 306, 122);
    place(itemLabel, x, catalogue + 4, 70, 20);
    place(kindCombo, x + 76, catalogue, 160, 200);
    place(itemId, x, catalogue + 38, 70, 26);
    place(itemName, x + 76, catalogue + 38, 238, 26);
    place(addButton, x, catalogue + 74, 98, 28);
    place(renameButton, x + 106, catalogue + 74, 98, 28);
    place(deleteButton, x + 212, catalogue + 74, 102, 28);
}

static void add_row(const Role *role, int depth)
{
    if (role == NULL) {
        return;
    }
    if (role_id(role) == app.selectedRole) {
        selectedRow = rowCount;
    }
    rows[rowCount] = role;
    rowDepths[rowCount++] = depth;

    const Role *child = role_first_child(role);
    while (child != NULL) {
        add_row(child, depth + 1);
        child = role_next_sibling(child);
    }
}

static int fill_items(const Item *item, const Item *target[])
{
    int count = 0;
    for (; item != NULL; item = item->next) {
        target[count++] = item;
    }
    return count;
}

static void fill_catalogue(void)
{
    const Item *item;
    if (combo_id(kindCombo) == 2) {
        item = workspace_actions(app.ws);
    } else {
        item = workspace_resources(app.ws);
    }
    ListView_DeleteAllItems(itemList);
    int highest = 0;
    for (; item != NULL; item = item->next) {
        char id[16];
        snprintf(id, sizeof id, "%d", item->id);
        list_set(itemList, list_add(itemList, id, item->id), 1, item->name);
        if (item->id > highest) {
            highest = item->id;
        }
    }
    set_id(itemId, highest < 2147483647 ? highest + 1 : 1);
}

void permissions_refresh(void)
{
    rowCount = 0;
    resourceCount = fill_items(workspace_resources(app.ws), resourceItems);
    actionCount = fill_items(workspace_actions(app.ws), actionItems);
    columnCount = resourceCount * actionCount;
    add_row(role_tree_root(workspace_roles(app.ws)), 0);
    selectedRow = limit(selectedRow, 0, rowCount - 1);
    selectedColumn = limit(selectedColumn, 0, columnCount - 1);
    fill_catalogue();
    show_selection();
    show_cell();
}

static void change_item(int id)
{
    char name[400];
    bool actions = combo_id(kindCombo) == 2;
    int item = read_id(itemId), selected = list_selected_data(itemList);
    get_text(itemName, name, sizeof name);
    if (id != ID_ADD_ITEM && selected == 0) {
        app_message(MESSAGE_ERROR, "Select a line of the catalogue first.");
        return;
    }
    RbStatus status;
    if (actions) {
        if (id == ID_ADD_ITEM) {
            status = workspace_add_action(app.ws, item, name);
        } else if (id == ID_RENAME_ITEM) {
            status = workspace_rename_action(app.ws, selected, name);
        } else {
            status = workspace_delete_action(app.ws, selected);
        }
    } else {
        if (id == ID_ADD_ITEM) {
            status = workspace_add_resource(app.ws, item, name);
        } else if (id == ID_RENAME_ITEM) {
            status = workspace_rename_resource(app.ws, selected, name);
        } else {
            status = workspace_delete_resource(app.ws, selected);
        }
    }
    if (app_result(status, "Catalogue updated.")) {
        set_text(itemName, "");
    }
}

void permissions_command(int id, int code)
{
    if (id == ID_ITEM_KIND && code == CBN_SELCHANGE) {
        fill_catalogue();
        return;
    }
    if (code != BN_CLICKED) {
        return;
    }
    if (id == ID_GRANT) {
        change_grant(true);
    } else if (id == ID_REVOKE) {
        change_grant(false);
    } else if (id >= ID_ADD_ITEM && id <= ID_DELETE_ITEM) {
        change_item(id);
    }
}
