#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2012-2014 Monty Program Ab
# Copyright (c) 2015-2025 MariaDB Corporation Ab

"""
Benchmark: SELECT 100 columns
Benchmark fetching a row with 100 integer columns.
"""

import pytest

from conftest import binary_cursor


def _binary_sql(driver_name):
    # a parameter is required: without one, binary cursors fall back to a text query
    if driver_name in ('mariadb', 'mariadb_c'):
        return "SELECT * FROM test100 WHERE 1 = ?"
    return "SELECT * FROM test100 WHERE 1 = %s"


@pytest.mark.usefixtures("setup_database")
def test_select_100_cols_text(benchmark, connection, driver_name):
    """Benchmark SELECT 100 columns using text protocol (no parameter, like other connectors)."""

    def select_100_cols():
        cursor = connection.cursor()
        cursor.execute("SELECT * FROM test100")
        row = cursor.fetchone()
        cursor.close()
        return len(row)

    benchmark(select_100_cols)


@pytest.mark.usefixtures("setup_database")
def test_select_100_cols_binary_prepare(benchmark, connection, driver_name):
    """Benchmark SELECT 100 columns using binary protocol: prepare + execute + close each time."""
    if driver_name == 'pymysql':
        pytest.skip(f"{driver_name} doesn't support binary protocol")
    sql = _binary_sql(driver_name)

    def select_100_cols():
        cursor = binary_cursor(connection, driver_name)
        cursor.execute(sql, (1,))
        row = cursor.fetchone()
        cursor.close()
        return len(row)

    benchmark(select_100_cols)


@pytest.mark.usefixtures("setup_database")
def test_select_100_cols_binary(benchmark, connection, driver_name):
    """Benchmark SELECT 100 columns using binary protocol, statement prepared once (execute only)."""
    if driver_name == 'pymysql':
        pytest.skip(f"{driver_name} doesn't support binary protocol")
    sql = _binary_sql(driver_name)
    cursor = binary_cursor(connection, driver_name)

    def select_100_cols():
        cursor.execute(sql, (1,))
        row = cursor.fetchone()
        return len(row)

    benchmark(select_100_cols)
    cursor.close()
