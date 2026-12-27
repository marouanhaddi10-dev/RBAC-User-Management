#ifndef RBAC_DEMO_DATA_H
#define RBAC_DEMO_DATA_H

#include "workspace.h"

/*
 * Builds the demonstration workspace of RBAC Studio V2:
 *
 *   Org [40]
 *   |-- Engineering [70]
 *   |   `-- Junior [20]
 *   |-- Audit [10]
 *   `-- Sales [50]
 *
 * Resources: Repo [1], Logs [2], Handbook [3]. Actions: Read [1], Write [2].
 * Users: Aya, Sami, Lina, Noor, Ilyas, Omar (Lina has Junior and Audit).
 * Direct grants: Org Read Handbook, Engineering Read Repo,
 *                Junior Write Repo, Audit Read Logs.
 *
 * Returns NULL if something fails. The caller destroys the workspace.
 */
Workspace *demo_workspace_create(void);

#endif
