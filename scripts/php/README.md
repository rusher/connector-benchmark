# PHP Benchmarks

This directory contains PHP benchmarks for MySQL/MariaDB connectors using the native `mysqli` extension.

## Structure

- `benchmark.php` - Main benchmark runner
- `benchs/` - Individual benchmark files

## Benchmarks

- **do_1.php** - Execute `DO 1` statement
- **select_1.php** - Execute `SELECT 1` query
- **select_1000_rows.php** - Select 1000 rows from test table
- **select_100_int_cols.php** - Select 100 integer columns
- **do_1000_params.php** - Execute prepared statement with 1000 parameters
- **insert_batch.php** - Batch insert 100 rows of 100 characters

## Running

```bash
# Install PHP and dependencies
./bench.sh -i -l php

# Run benchmarks
./bench.sh -l php
```

## Configuration

The benchmarks use environment variables for database connection:
- `TEST_DB_HOST` (default: localhost)
- `TEST_DB_PORT` (default: 3306)
- `TEST_DB_DATABASE` (default: testj)
- `TEST_DB_USER` (default: root)
- `TEST_DB_PASSWORD` (default: empty)

## Output

Results are written to `bench_results_php.json` in Google Benchmark JSON format.
