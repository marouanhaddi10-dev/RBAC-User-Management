# RBAC-User-Management

**Part of:** *Role-based Access Control Using Hierarchical Data Structures* (RBAC Studio V2)
**Module:** Advanced Algorithms, EIDIA, Cybersecurity 2026-2027, group G2, Team 2
**Part:** Users, role assignments and permissions (Marouane)

This repository isolates the "Users and permissions" part of the team project so it can be built, run and tested alone. The algorithms are the ones of RBAC Studio V2 and are copied **unchanged**. Only the console demo and the tests are new.

## What this part does

| Topic | Where | Structure / algorithm |
|---|---|---|
| Users | `src/workspace.c` | Singly linked list `User`; tail pointer `lastUser` makes append O(1) |
| Role assignments | `src/workspace.c` | Each user owns a linked list of `Assignment` nodes pointing to a `Role`; duplicate check by one walk |
| Direct permissions | `src/workspace.c`, `deps/role_tree.c` | Each role owns a linked list of `Permission(resource, action)` |
| Grant state (Direct / Inherited / Both / none) | `deps/role_tree.c` (`role_grant_state`) | Climbs `role->parent` until an ancestor grants |
| Safe deletion | `src/workspace.c` | A resource or action used by a grant, and a role used by a user, cannot be deleted |

### Rules (team conventions)

- A child role inherits the rights of all its ancestors. Grants are additive, a child never changes its parent.
- A user may hold several roles; their rights are the union.
- A permission is a pair `(resource, action)` attached to a role.
- Revoking removes only the **direct** grant. An inherited right is removed at its source.
- Every function returns a status (`RB_OK` or an error such as `RB_ERR_DUPLICATE_ASSIGNMENT`); on error nothing changes.

### Complexity

| Operation | Cost |
|---|---|
| Add user | O(1) if the ID is above the largest known, else O(u) to check duplicates |
| Find user | O(u) |
| Assign / unassign role | O(u + h + k): find user, find role in the BST, walk k assignments |
| Delete user | O(u + k) |
| Grant state of one cell | O(h) climbing to the root |
| Delete resource/action (in-use check) | O(R * p) over roles and their permissions |

`u` users, `k` roles per user, `h` tree height, `R` roles, `p` permissions per role.

## Layout

```
include/    workspace.h, demo_data.h
src/        workspace.c  (my part, V2 unchanged)
            demo_data.c  (new: builds the demo workspace)
            main.c       (new: console menu and scripted demo)
deps/       shared files of the team project, needed to compile alone:
            role_tree.*, role_index.* (hierarchy and BST, Mamoun's part),
            common.*, alloc.c (status codes, names, allocation)
tests/      test_user_management.c (new: 58 checks)
gui_reference/  my Windows GUI files, for reading only (see its README)
docs/       CONTRIBUTION.md
```

`deps/` is not my part. It is the minimum from the other members' code that `workspace.c` calls (role lookup by ID and the role tree).

## Build and run

Linux / macOS / MSYS2:

```
make            # builds rbac_users and test_users
make test       # runs the 58 checks
make demo       # scripted walk-through
./rbac_users    # interactive menu
```

Windows (MinGW-w64 gcc on PATH): double-click `build.bat`, then run `rbac_users.exe`, `rbac_users.exe --demo`, `test_users.exe`.

The build uses `-std=c11 -Wall -Wextra -pedantic -Wshadow` and produces no warnings.

## Demo data

```
Org [40]
 |- Engineering [70]
 |   `- Junior [20]
 |- Audit [10]
 `- Sales [50]
```

Resources Repo [1], Logs [2], Handbook [3]; actions Read [1], Write [2]. Users Aya, Sami, Lina, Noor, Ilyas, Omar. Direct grants: Org reads Handbook, Engineering reads Repo, Junior writes Repo, Audit reads Logs.

## What is original here

`src/workspace.c`, `include/workspace.h` and everything in `deps/` and `gui_reference/` are files of the team project (V2). `src/main.c`, `src/demo_data.c`, `include/demo_data.h`, `tests/test_user_management.c`, the Makefile and `build.bat` were added to run this part alone.

## Defense checklist

1. Open `include/workspace.h`: `User`, `Assignment`, `Permission` structures.
2. Open `src/workspace.c`: `workspace_add_user`, `workspace_assign`, `workspace_unassign`, `workspace_delete_user`, `search_grants`.
3. Open `deps/role_tree.c`: `role_grant_state`.
4. Run `make test`, then `./rbac_users --demo` and show steps 8 to 12 (Direct, Inherited, Both).
