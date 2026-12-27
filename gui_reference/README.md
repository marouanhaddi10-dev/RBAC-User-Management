# GUI files of this part (reference only)

`page_users.c`, `page_permissions.c`, `util.c`, `ids.h` and `gui_test.c` are the Windows interface files of the Users and permissions part, copied unchanged from RBAC Studio V2.

They use Win32 and the other pages of the application, so they **do not compile on their own**. They compile only inside the full project. They are kept here so the code can be read and explained from GitHub. The console demo in `src/main.c` is what runs standalone.
