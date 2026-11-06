#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2012-2014 Monty Program Ab
# Copyright (c) 2015-2025 MariaDB Corporation Ab

"""
Benchmark: SELECT 1000 rows
Benchmark fetching 1000 rows with text and binary protocol.
"""

import pytest

from conftest import binary_cursor


# same table as other connector benchmarks (created by setup/setup.py)
SQL = "select * from 1000rows"


def _sql(driver_name):
    if driver_name in ('mariadb', 'mariadb_c'):
        return SQL + " WHERE 1 = ?"
    return SQL + " WHERE 1 = %s"


@pytest.mark.usefixtures("setup_database")
def test_select_1000_rows_text(benchmark, connection, driver_name):
    """Benchmark SELECT 1000 rows using text protocol (regular execute)."""
    sql = _sql(driver_name)

    def select_1000_rows():
        cursor = connection.cursor()
        cursor.execute(sql, (1,))
        rows = cursor.fetchall()
        cursor.close()
        return len(rows)

    benchmark(select_1000_rows)


@pytest.mark.usefixtures("setup_database")
def test_select_1000_rows_binary(benchmark, connection, driver_name):
    """Benchmark SELECT 1000 rows using binary protocol, statement prepared once (execute only)."""
    if driver_name == 'pymysql':
        pytest.skip(f"{driver_name} doesn't support binary protocol")
    sql = _sql(driver_name)
    cursor = binary_cursor(connection, driver_name)

    def select_1000_rows():
        cursor.execute(sql, (1,))
        rows = cursor.fetchall()
        return len(rows)

    benchmark(select_1000_rows)
    cursor.close()
