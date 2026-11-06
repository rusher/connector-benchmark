#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2012-2014 Monty Program Ab
# Copyright (c) 2015-2025 MariaDB Corporation Ab

"""
Benchmark: DO with 1000 parameters
Benchmark parameter binding with many parameters.
"""

import pytest

from conftest import binary_cursor


SQL = "DO " + ",".join(["?" for _ in range(1000)])
SQL_PERCENT = "DO " + ",".join(["%s" for _ in range(1000)])
PARAMS = list(range(1, 1001))


def _sql(driver_name):
    return SQL if driver_name in ('mariadb', 'mariadb_c') else SQL_PERCENT


def test_do_1000_params_text(benchmark, connection, driver_name):
    """Benchmark DO with 1000 parameters using text protocol."""
    sql = _sql(driver_name)
    cursor = connection.cursor()

    def do_1000_params():
        cursor.execute(sql, PARAMS)

    benchmark(do_1000_params)
    cursor.close()


def test_do_1000_params_binary(benchmark, connection, driver_name):
    """Benchmark DO with 1000 parameters using binary protocol, statement prepared once (execute only)."""
    if driver_name == 'pymysql':
        pytest.skip(f"{driver_name} doesn't support binary protocol")
    sql = _sql(driver_name)
    cursor = binary_cursor(connection, driver_name)

    def do_1000_params():
        cursor.execute(sql, PARAMS)

    benchmark(do_1000_params)
    cursor.close()
