#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2012-2014 Monty Program Ab
# Copyright (c) 2015-2025 MariaDB Corporation Ab

"""
Benchmark: Batch INSERT
Benchmark batch insert operations with 100 rows.
"""

import random

import pytest


chars = [ "1", "2", "3", "4", "5", "6", "7", "8", "9", "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "\\Z", "😎", "🌶", "🎤", "🥂" ]


def random_string(length):
    return "".join(random.choice(chars) for _ in range(length))


@pytest.mark.usefixtures("setup_database")
def test_insert_batch(benchmark, connection, driver_name):
    """Benchmark batch insert of 100 rows (BLACKHOLE table, like other connectors)."""
    if driver_name in ('mariadb', 'mariadb_c'):
        sql = "INSERT INTO perfTestTextBatch(t0) VALUES (?)"
    else:
        sql = "INSERT INTO perfTestTextBatch(t0) VALUES (%s)"
    # data built once, outside the timed function
    s = random_string(100)
    vals = [(s,) for _ in range(100)]

    def insert_batch():
        cursor = connection.cursor()
        cursor.executemany(sql, vals)
        cursor.close()

    benchmark(insert_batch)
