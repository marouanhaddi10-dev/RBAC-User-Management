CC      = gcc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -pedantic -Wshadow -Iinclude -Ideps
CORE    = src/workspace.c src/demo_data.c deps/role_tree.c deps/role_index.c deps/common.c deps/alloc.c

all: rbac_users test_users

rbac_users: $(CORE) src/main.c
	$(CC) $(CFLAGS) $^ -o $@

test_users: $(CORE) tests/test_user_management.c
	$(CC) $(CFLAGS) $^ -o $@

test: test_users
	./test_users

demo: rbac_users
	./rbac_users --demo

clean:
	rm -f rbac_users test_users rbac_users.exe test_users.exe
