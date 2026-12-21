/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 gasb07
 * app.db / appinfo.db access. */
#pragma once

#include <stdint.h>

#include "nm_ps4pkg_pkg.h"

/* Read only: the system databases are written by the system alone. */
int p4m_db_is_registered(const char *title_id);
