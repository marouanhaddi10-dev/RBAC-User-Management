#include "app.h"

#include <stdio.h>
#include <stdlib.h>

#include "csv.h"

int S(int logical)
{
    static int dpi;
    if (dpi == 0) {
        HDC screen = GetDC(NULL);
        dpi = GetDeviceCaps(screen, LOGPIXELSX);
        ReleaseDC(NULL, screen);
    }
    return MulDiv(logical, dpi, 96);
}

const wchar_t *wide(const char *text)
{
    static wchar_t buffers[16][1024];
    static int next;
    wchar_t *buffer = buffers[next];
    next = (next + 1) % 16;
    if (MultiByteToWideChar(CP_UTF8, 0, text, -1, buffer, 1024) == 0) {
        buffer[1023] = L'\0';
    }
    return buffer;
}

void to_utf8(const wchar_t *text, char *out, int size)
{
    if (WideCharToMultiByte(CP_UTF8, 0, text, -1, out, size, NULL, NULL) == 0) {
        out[0] = '\0';
    }
}

HWND make_control(HWND parent, const wchar_t *className, const wchar_t *text, DWORD style, int id)
{
    DWORD extended;
    if (lstrcmpW(className, L"EDIT") == 0 && (style & ES_READONLY) == 0) {
        extended = WS_EX_CLIENTEDGE;
    } else {
        extended = 0;
    }
    HWND control = CreateWindowExW(extended, className, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10,
                                   parent, (HMENU)(INT_PTR)id, app.instance, NULL);
    SendMessageW(control, WM_SETFONT, (WPARAM)app.font, FALSE);
    return control;
}

HWND make_label(HWND parent, const wchar_t *text)
{
    return make_control(parent, L"STATIC", text, SS_NOPREFIX, 0);
}

HWND make_edit(HWND parent, const wchar_t *hint, int id)
{
    HWND edit = make_control(parent, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, id);
    SendMessageW(edit, EM_SETCUEBANNER, TRUE, (LPARAM)hint);
    return edit;
}

HWND make_button(HWND parent, const wchar_t *text, int id)
{
    return make_control(parent, L"BUTTON", text, WS_TABSTOP | BS_PUSHBUTTON, id);
}

HWND make_combo(HWND parent, int id, bool editable)
{
    DWORD kind;
    if (editable) {
        kind = CBS_DROPDOWN | CBS_AUTOHSCROLL;
    } else {
        kind = CBS_DROPDOWNLIST;
    }
    return make_control(parent, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | kind, id);
}

HWND make_list(HWND parent, int id)
{
    HWND list = make_control(parent, WC_LISTVIEWW, L"",
                             WS_TABSTOP | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, id);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    return list;
}

void place(HWND control, int x, int y, int width, int height)
{
    MoveWindow(control, S(x), S(y), S(width > 0 ? width : 0), S(height > 0 ? height : 0), TRUE);
}

void set_text(HWND control, const char *text)
{
    int size = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t *copy = malloc((size_t)size * sizeof *copy);
    if (copy == NULL) {
        return;
    }
    MultiByteToWideChar(CP_UTF8, 0, text, -1, copy, size);
    SetWindowTextW(control, copy);
    free(copy);
}

void get_text(HWND control, char *out, int size)
{
    wchar_t text[1024];
    GetWindowTextW(control, text, 1024);
    to_utf8(text, out, size);
}

int read_id(HWND edit)
{
    char text[64];
    int id = 0;
    get_text(edit, text, sizeof text);
    if (csv_parse_id(text, &id)) {
        return id;
    }
    return 0;
}

void set_id(HWND edit, int id)
{
    char text[16];
    snprintf(text, sizeof text, "%d", id);
    set_text(edit, text);
}

void combo_add(HWND combo, const char *text, int id)
{
    LRESULT row = SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)wide(text));
    SendMessageW(combo, CB_SETITEMDATA, (WPARAM)row, id);
}

int combo_id(HWND combo)
{
    LRESULT row = SendMessageW(combo, CB_GETCURSEL, 0, 0);
    if (row == CB_ERR) {
        return 0;
    }
    return (int)SendMessageW(combo, CB_GETITEMDATA, (WPARAM)row, 0);
}

void combo_select_id(HWND combo, int id)
{
    LRESULT count = SendMessageW(combo, CB_GETCOUNT, 0, 0);
    for (LRESULT row = 0; row < count; row++) {
        if ((int)SendMessageW(combo, CB_GETITEMDATA, (WPARAM)row, 0) == id) {
            SendMessageW(combo, CB_SETCURSEL, (WPARAM)row, 0);
            return;
        }
    }
}

void append_role_label(StrBuf *out, const Role *role)
{
    strbuf_append(out, role_name(role));
    strbuf_append(out, " [");
    strbuf_append_int(out, role_id(role));
    strbuf_append(out, "]");
}

static void add_role_to_combo(const Role *role, int depth, HWND combo)
{
    if (role == NULL) {
        return;
    }
    StrBuf text;
    strbuf_init(&text);
    for (int i = 0; i < depth && i < 12; i++) {
        strbuf_append(&text, "   ");
    }
    append_role_label(&text, role);
    combo_add(combo, strbuf_text(&text), role_id(role));
    strbuf_free(&text);

    const Role *child = role_first_child(role);
    while (child != NULL) {
        add_role_to_combo(child, depth + 1, combo);
        child = role_next_sibling(child);
    }
}

void combo_fill_roles(HWND combo, int selectedId)
{
    SendMessageW(combo, WM_SETREDRAW, FALSE, 0);
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    add_role_to_combo(role_tree_root(workspace_roles(app.ws)), 0, combo);
    combo_select_id(combo, role_id(role_tree_root(workspace_roles(app.ws))));
    combo_select_id(combo, selectedId);
    SendMessageW(combo, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(combo, NULL, TRUE);
}

void list_column(HWND list, int index, const wchar_t *title, int width)
{
    wchar_t copy[64];
    lstrcpynW(copy, title, 64);
    LVCOLUMNW column = { .mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM, .cx = S(width), .pszText = copy, .iSubItem = index };
    SendMessageW(list, LVM_INSERTCOLUMNW, (WPARAM)index, (LPARAM)&column);
}

int list_add(HWND list, const char *text, int data)
{
    LVITEMW item = { .mask = LVIF_TEXT | LVIF_PARAM, .iItem = 0x7FFFFFFF, .lParam = data };
    item.pszText = (wchar_t *)(UINT_PTR)wide(text);
    return (int)SendMessageW(list, LVM_INSERTITEMW, 0, (LPARAM)&item);
}

void list_set(HWND list, int row, int column, const char *text)
{
    LVITEMW item = { .iSubItem = column };
    item.pszText = (wchar_t *)(UINT_PTR)wide(text);
    SendMessageW(list, LVM_SETITEMTEXTW, (WPARAM)row, (LPARAM)&item);
}

static int row_data(HWND list, int row)
{
    LVITEMW item = { .mask = LVIF_PARAM, .iItem = row };
    if (SendMessageW(list, LVM_GETITEMW, 0, (LPARAM)&item)) {
        return (int)item.lParam;
    }
    return 0;
}

int list_selected_data(HWND list)
{
    int row = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (row < 0) {
        return 0;
    }
    return row_data(list, row);
}

void list_select_data(HWND list, int data)
{
    int count = ListView_GetItemCount(list);
    for (int row = 0; row < count; row++) {
        if (row_data(list, row) == data) {
            ListView_SetItemState(list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(list, row, FALSE);
            return;
        }
    }
}
