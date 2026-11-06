#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2012-2014 Monty Program Ab
# Copyright (c) 2015-2025 MariaDB Corporation Ab

"""
Benchmark: Batch INSERT (async)
Benchmark batch inserting 100 rows using async connection.
"""

import pytest
from conftest import get_async_cursor
from test_bench_insert_batch import random_string


@pytest.mark.asyncio
@pytest.mark.async_benchmark(rounds=1000, warmup_rounds=100)
async def test_insert_batch_async(async_benchmark, async_connection, driver_name, setup_database, capture_benchmark_result):
    """Benchmark batch INSERT of 100 rows using async connection."""
    
    # Prepare data
    # same data as sync benchmark and other connectors
    s = random_string(100)
    data = [(s,) for _ in range(100)]
    
    async def insert_batch():
        async with get_async_cursor(async_connection, driver_name) as cursor:
            if driver_name == 'async-mariadb':
                await cursor.executemany("INSERT INTO perfTestTextBatch(t0) VALUES (?)", data)
            else:  # mysql_connector_async, asyncmy use %s
                await cursor.executemany("INSERT INTO perfTestTextBatch(t0) VALUES (%s)", data)
            return cursor.rowcount
    
    result = await async_benchmark(insert_batch)
    return capture_benchmark_result(result)
