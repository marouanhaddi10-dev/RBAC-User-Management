# Contribution: HADDI Marouan

**Project:** RBAC Studio V2, role-based access control with hierarchical data structures
**Module:** Advanced Algorithms, EIDIA, Cybersecurity 2026-2027, group G2, Team 2
**Oral defense order:** 2 of 4 (about 5 minutes)

## My part: users and permissions

I am responsible for the users, their role assignments, and the permission matrix. An assignment links a user to an existing role. A permission links a role to a resource and an action. My part shows how to change these links without losing the other rights.

Team split for the defense:

| Order | Member | Part |
|---|---|---|
| 1 | Mamoun | Role hierarchy and BST |
| **2** | **Marouane** | **Users and permissions** |
| 3 | Ahmed | Access decisions and requests |
| 4 | Hamza | CSV import and saving |

## Files in my part (7 files, 2,317 lines)

| File | Folder | Lines | Role in the project |
|---|---|---|---|
| `workspace.c` | `src/core` | 594 | Users, assignments, resources, actions, grants, stored requests |
| `workspace.h` | `src/core` | 72 | Types (`User`, `Assignment`, `Item`, `Request`) and public operations |
| `page_users.c` | `src/gui` | 218 | Users & Assignments tab |
| `page_permissions.c` | `src/gui` | 517 | Permission matrix and the resource/action catalogue |
| `util.c` | `src/gui` | 246 | Helpers for controls, lists, combos, text, DPI scaling |
| `ids.h` | `src/gui` | 30 | Identifiers of the interface controls |
| `gui_test.c` | `tests` | 640 | Automated test of the real window |

## What this part does

### Users and assignments (`workspace.c`, `workspace.h`)

| Function | Lines | Behaviour |
|---|---|---|
| `find_user` | 222-229 | Linear search by ID in the linked list of users |
| `workspace_add_user` | 244-277 | Validates ID, name, duplicate and limit; appends at the end (`lastUser`); new user has no role, so no right |
| `workspace_rename_user` | 279-290 | Changes the name only; the ID is permanent |
| `workspace_delete_user` | 292-314 | Unlinks the user (head or middle), updates `lastUser`, frees the assignments |
| `workspace_assign` | 316-350 | Finds user and role, refuses a duplicate before allocating, links the new node |
| `workspace_unassign` | 352-379 | Unlinks one assignment; the role itself stays for other users |
| `free_user` | 155-163 | Frees the assignment list, then the user |

Each user owns a singly linked list `assignments`. Each node holds a pointer to a role and a `next` link. Two users can share a role without sharing their nodes.

### Permissions, resources and actions (`workspace.c`)

| Function | Lines | Behaviour |
|---|---|---|
| `ItemList` helpers (`items_add`, `items_find`, `items_rename`, `items_remove`) | 5-118 | One implementation for both resources and actions |
| `search_grants`, `grant_exists` | 381-411 | Recursive walk of the hierarchy to find out whether a resource or action is used |
| `workspace_delete_resource`, `workspace_delete_action` | 432-473 | Refused (`RB_ERR_IN_USE`) while a grant uses the item |
| `check_grant_ids` | 475-487 | Validates role, resource and action before any change |
| `workspace_grant`, `workspace_revoke` | 489-507 | Add or remove a direct grant |
| Stored requests (`workspace_add_request`, `workspace_delete_request`, `find_request`, `workspace_next_request_id`) | 509-594 | Linked list of requests with tail pointer |

### Interface (`page_users.c`, `page_permissions.c`)

| Item | Lines | Behaviour |
|---|---|---|
| `add_user`, `delete_user`, `users_command` | `page_users.c` 157-218 | Buttons call the engine; the interface never decides a right |
| `fill_users`, `show_user`, `append_assignments` | `page_users.c` 56-122 | List of users with their roles, filter by name or ID |
| `draw_grant` | `page_permissions.c` 128-148 | Text and colour per state (No grant, Direct, Inherited, Both) |
| `paint_matrix` | `page_permissions.c` 189-212 | Double-buffered drawing of the matrix |
| `show_cell`, `append_cell_reason` | `page_permissions.c` 214-256 | Explains the selected cell and enables Grant or Revoke |
| `change_grant` | `page_permissions.c` 265-276 | Adds or removes a direct grant |
| `handle_key`, `handle_click`, `matrix_proc` | `page_permissions.c` 278-362 | Arrow keys, Space toggle, mouse, scrolling |
| `add_row` | `page_permissions.c` 406-422 | Recursive DFS that builds the rows (one row per role) |
| `change_item`, `fill_catalogue` | `page_permissions.c` 433-499 | Add, rename, delete resources and actions |

The matrix has one row per role (DFS order) and one column per (resource, action) pair. A column index decodes as resource `column / actionCount` and action `column % actionCount`.

### Helpers and identifiers (`util.c`, `ids.h`)

- `S` scales sizes with the screen DPI; `wide` and `to_utf8` convert text.
- `make_label`, `make_edit`, `make_button`, `make_combo`, `make_list` and `place` create and position controls.
- `combo_fill_roles` fills a combo with the roles, indented by depth.
- `list_add`, `list_set`, `list_selected_data` and `list_select_data` manage list views.
- `ids.h` groups control IDs by page (400 users, 500 matrix and catalogue), so the test can find each control.

### Test (`gui_test.c`)

- `test_users` (lines 421-451): Lina has two roles; removing Audit removes `Logs / Read` but keeps `Repo / Read` through Junior; assigning Audit twice is refused; add, rename, filter and delete a user.
- `test_matrix` (lines 458-506): arrow keys, Space, Revoke, mouse selection, add, rename and delete resources and actions, and a resource used by a grant is kept.
- The test reads list contents from the other process with `VirtualAllocEx` and `ReadProcessMemory`.
- Recorded result for the whole interface: 126 screen checks and 48 file checks, 0 failed.

## Grant states

| Direct grant | Ancestor grants it | State |
|---|---|---|
| no | no | No grant |
| yes | no | Direct |
| no | yes | Inherited |
| yes | yes | Both |

Revoking a direct grant on a `Both` cell leaves the right in place because it is still inherited. To remove it, act on the source role. Space toggles the direct grant only.

## Complexity

| Operation | Cost |
|---|---|
| Find a user | O(u) |
| Assign a role | O(u + h + k): user search, BST search for the role, walk of the k assignments; the final link is O(1) |
| Add a user | O(1) when the ID is above the highest one, otherwise O(u) |
| Delete a user | O(u + k) |
| Check a resource or action in use | O(R x p): walk of the R roles, p grants per role |

## Demonstration

1. In **Users & Assignments**, select Lina. She has Junior and Audit. Assign Audit again: the list stays unchanged.
2. In **Resources & Permissions**, select Junior and `Repo / Read`: Inherited. Press Space: Both. Press Space again: Inherited.

## Course notions used

- Singly linked list and self-referential structures (Chapter 2).
- Abstract data types: the interface calls `workspace.h` operations instead of changing pointers (Chapter 1).
- Search by ID in the BST and recursive traversal of the hierarchy (Chapter 4).

## Note

The code of RBAC Studio V2 is shared in the team's single ZIP. This file documents the scope assigned to my part and the places where it can be found.
