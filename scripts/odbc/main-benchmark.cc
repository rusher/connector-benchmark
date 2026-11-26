#include <benchmark/benchmark.h>
#include <iostream>
#include <string>
#include <cstring>
#include <vector>
#include <stdlib.h>
#include <stdio.h>
#include <sql.h>
#include <sqlext.h>

#define OPERATION_PER_SECOND_LABEL "nb operations per second"

std::string GetEnvironmentVariableOrDefault(const std::string& variable_name,
                                            const std::string& default_value)
{
    const char* value = getenv(variable_name.c_str());
    return value ? value : default_value;
}

const int MAX_THREAD = atoi(GetEnvironmentVariableOrDefault("TEST_DB_THREAD", "1").c_str());
std::string DB_PORT = GetEnvironmentVariableOrDefault("TEST_DB_PORT", "3306");
std::string DB_DATABASE = GetEnvironmentVariableOrDefault("TEST_DB_DATABASE", "bench");
std::string DB_USER = GetEnvironmentVariableOrDefault("TEST_DB_USER", "root");
std::string DB_HOST = GetEnvironmentVariableOrDefault("TEST_DB_HOST", "127.0.0.1");
// when set, connect through this Unix domain socket instead of TCP (SOCKET= is understood by both MariaDB and MySQL ODBC drivers)
std::string DB_SOCKET = GetEnvironmentVariableOrDefault("TEST_DB_SOCKET", "");
std::string SERVER_PART = DB_SOCKET.empty() ? "SERVER=" + DB_HOST + ";PORT=" + DB_PORT : "SERVER=localhost;SOCKET=" + DB_SOCKET;
std::string DB_PASSWORD = GetEnvironmentVariableOrDefault("TEST_DB_PASSWORD", "");

const std::string TYPE = "MariaDB ODBC";
// the MySQL ODBC driver has no bulk (parameter array) execution, the matching test is registered for MariaDB only
const bool IS_MYSQL = GetEnvironmentVariableOrDefault("ODBC_DRIVER_NAME", "").find("MySQL") != std::string::npos;
// the MariaDB ODBC driver caches server-side prepared statements per connection (PSCACHESIZE, default 250): a SQLPrepare of an
// already seen query costs no round trip. Tests that measure the prepare itself (like the C benchmark) connect with the cache off.
const std::string NO_PS_CACHE = IS_MYSQL ? "" : "PSCACHESIZE=0;";

// same alphabet as the C benchmark: 100 characters, some of them multi-byte
std::vector<std::string> chars = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "\\Z", "😎", "🌶", "🎤", "🥂" };

std::string randomString(int length) {
  std::string result = "";
  for (int i = length; i > 0; --i) {
    result += chars[rand() % (chars.size() - 1)];
  }
  return result;
}

#define check_error(handle, handle_type, msg) \
do { \
  SQLCHAR sqlstate[6], message[SQL_MAX_MESSAGE_LENGTH]; \
  SQLINTEGER native_error; \
  SQLSMALLINT length; \
  if (SQLGetDiagRec(handle_type, handle, 1, sqlstate, &native_error, message, sizeof(message), &length) == SQL_SUCCESS) { \
    fprintf(stderr, "%s: %s (%s)\n", msg, message, sqlstate); \
  } else { \
    fprintf(stderr, "%s\n", msg); \
  } \
  exit(1); \
} while(0)

struct ODBCConnection {
  SQLHENV env;
  SQLHDBC dbc;
  
  // extraOptions: driver options appended to the connection string (e.g. "PSCACHESIZE=0;")
  ODBCConnection(const std::string& extraOptions = "") {
    // Allocate environment handle
    if (SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env) != SQL_SUCCESS) {
      fprintf(stderr, "Failed to allocate environment handle\n");
      exit(1);
    }
    
    // Set ODBC version
    if (SQLSetEnvAttr(env, SQL_ATTR_ODBC_VERSION, (SQLPOINTER)SQL_OV_ODBC3, 0) != SQL_SUCCESS) {
      check_error(env, SQL_HANDLE_ENV, "Failed to set ODBC version");
    }
    
    // Allocate connection handle
    if (SQLAllocHandle(SQL_HANDLE_DBC, env, &dbc) != SQL_SUCCESS) {
      check_error(env, SQL_HANDLE_ENV, "Failed to allocate connection handle");
    }
    
    // Build connection string
    // Try environment variable first, then registered driver name, then direct path
    const char* driver_name = getenv("ODBC_DRIVER_NAME");
    std::string conn_str;
    
    if (driver_name) {
      // Use environment variable
      conn_str = "DRIVER={" + std::string(driver_name) + "};" + SERVER_PART +
                 ";DATABASE=" + DB_DATABASE + 
                 ";UID=" + DB_USER + ";PWD=" + DB_PASSWORD + ";";
      // MySQL ODBC defaults to SSLMODE=PREFERRED
      if (std::string(driver_name).find("MySQL") != std::string::npos) {
        conn_str += "SSLMODE=DISABLED;";
        // optional: authentication plugin location when the driver isn't installed in its default path
        const char* plugin_dir = getenv("TEST_MYSQL_PLUGIN_DIR");
        if (plugin_dir) {
          conn_str += "PLUGIN_DIR=" + std::string(plugin_dir) + ";";
        }
      }
    } else {
      // Try registered driver name first
      conn_str = "DRIVER={MariaDB ODBC};" + SERVER_PART +
                 ";DATABASE=" + DB_DATABASE + 
                 ";UID=" + DB_USER + ";PWD=" + DB_PASSWORD + ";";
    }
    conn_str += extraOptions;
    
    // Connect to database
    SQLCHAR outstr[1024];
    SQLSMALLINT outstrlen;
    SQLRETURN ret = SQLDriverConnect(dbc, NULL, (SQLCHAR*)conn_str.c_str(), SQL_NTS,
                                     outstr, sizeof(outstr), &outstrlen, SQL_DRIVER_NOPROMPT);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(dbc, SQL_HANDLE_DBC, "Failed to connect to database");
    }
  }
  
  ~ODBCConnection() {
    if (dbc) {
      SQLDisconnect(dbc);
      SQLFreeHandle(SQL_HANDLE_DBC, dbc);
    }
    if (env) {
      SQLFreeHandle(SQL_HANDLE_ENV, env);
    }
  }
};

// Benchmark: DO 1 (text protocol, no result set)
static void BM_DO_1(benchmark::State& state) {
  ODBCConnection conn;
  SQLHSTMT stmt;

  for (auto _ : state) {
    SQLAllocHandle(SQL_HANDLE_STMT, conn.dbc, &stmt);

    // "DO 1;" and not "DO 1": the MariaDB ODBC driver rejects statements shorter than 5 characters before sending them
    SQLRETURN ret = SQLExecDirect(stmt, (SQLCHAR*)"DO 1;", SQL_NTS);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "DO 1 failed");
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
  }

  state.SetLabel(OPERATION_PER_SECOND_LABEL);
  state.counters["Type"] = benchmark::Counter(0, benchmark::Counter::kAvgIterations);
}
BENCHMARK(BM_DO_1)->Threads(MAX_THREAD)->UseRealTime();

// Benchmark: SELECT 1
static void BM_SELECT_1(benchmark::State& state) {
  ODBCConnection conn;
  SQLHSTMT stmt;
  
  for (auto _ : state) {
    SQLAllocHandle(SQL_HANDLE_STMT, conn.dbc, &stmt);
    
    SQLRETURN ret = SQLExecDirect(stmt, (SQLCHAR*)"SELECT 1", SQL_NTS);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "SELECT 1 failed");
    }
    
    SQLINTEGER result;
    SQLFetch(stmt);
    SQLGetData(stmt, 1, SQL_C_SLONG, &result, 0, NULL);
    
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
  }
  
  state.SetLabel(OPERATION_PER_SECOND_LABEL);
  state.counters["Type"] = benchmark::Counter(0, benchmark::Counter::kAvgIterations);
}
BENCHMARK(BM_SELECT_1)->Threads(MAX_THREAD)->UseRealTime();

// Benchmark: SELECT 1000 rows - TEXT
static void BM_SELECT_1000_ROWS_TEXT(benchmark::State& state) {
  ODBCConnection conn;
  SQLHSTMT stmt;
  
  for (auto _ : state) {
    SQLAllocHandle(SQL_HANDLE_STMT, conn.dbc, &stmt);
    
    SQLRETURN ret = SQLExecDirect(stmt, (SQLCHAR*)"SELECT * FROM 1000rows WHERE 1 = 1", SQL_NTS);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "SELECT 1000 rows failed");
    }
    
    SQLBIGINT id;
    SQLCHAR val[101];
    while (SQLFetch(stmt) == SQL_SUCCESS) {
      SQLGetData(stmt, 1, SQL_C_SBIGINT, &id, 0, NULL);
      SQLGetData(stmt, 2, SQL_C_CHAR, val, sizeof(val), NULL);
    }
    
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
  }
  
  state.SetLabel(OPERATION_PER_SECOND_LABEL);
  state.counters["Type"] = benchmark::Counter(0, benchmark::Counter::kAvgIterations);
}
BENCHMARK(BM_SELECT_1000_ROWS_TEXT)->Threads(MAX_THREAD)->UseRealTime();

// Benchmark: SELECT 1000 rows - BINARY (prepared statement)
static void BM_SELECT_1000_ROWS_BINARY(benchmark::State& state) {
  ODBCConnection conn;
  SQLHSTMT stmt;
  
  SQLAllocHandle(SQL_HANDLE_STMT, conn.dbc, &stmt);
  
  // Prepare statement
  SQLRETURN ret = SQLPrepare(stmt, (SQLCHAR*)"SELECT * FROM 1000rows WHERE 1 = ?", SQL_NTS);
  if (!SQL_SUCCEEDED(ret)) {
    check_error(stmt, SQL_HANDLE_STMT, "Prepare SELECT 1000 rows failed");
  }
  
  SQLINTEGER param = 1;
  SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &param, 0, NULL);
  
  for (auto _ : state) {
    ret = SQLExecute(stmt);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "Execute SELECT 1000 rows failed");
    }
    
    SQLBIGINT id;
    SQLCHAR val[101];
    while (SQLFetch(stmt) == SQL_SUCCESS) {
      SQLGetData(stmt, 1, SQL_C_SBIGINT, &id, 0, NULL);
      SQLGetData(stmt, 2, SQL_C_CHAR, val, sizeof(val), NULL);
    }
    
    SQLCloseCursor(stmt);
  }
  
  SQLFreeHandle(SQL_HANDLE_STMT, stmt);
  
  state.SetLabel(OPERATION_PER_SECOND_LABEL);
  state.counters["Type"] = benchmark::Counter(1, benchmark::Counter::kAvgIterations);
}
BENCHMARK(BM_SELECT_1000_ROWS_BINARY)->Threads(MAX_THREAD)->UseRealTime();

// Benchmark: SELECT 100 int cols - TEXT
static void BM_SELECT_100_INT_TEXT(benchmark::State& state) {
  ODBCConnection conn;
  SQLHSTMT stmt;
  
  for (auto _ : state) {
    SQLAllocHandle(SQL_HANDLE_STMT, conn.dbc, &stmt);
    
    SQLRETURN ret = SQLExecDirect(stmt, (SQLCHAR*)"SELECT * FROM test100", SQL_NTS);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "SELECT 100 int cols failed");
    }
    
    SQLINTEGER values[100];
    if (SQLFetch(stmt) == SQL_SUCCESS) {
      for (int i = 0; i < 100; i++) {
        SQLGetData(stmt, i + 1, SQL_C_SLONG, &values[i], 0, NULL);
      }
    }
    
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
  }
  
  state.SetLabel(OPERATION_PER_SECOND_LABEL);
  state.counters["Type"] = benchmark::Counter(0, benchmark::Counter::kAvgIterations);
}
BENCHMARK(BM_SELECT_100_INT_TEXT)->Threads(MAX_THREAD)->UseRealTime();

// Benchmark: SELECT 100 int cols - BINARY prepare+execute+close (server-side prepare and close on every iteration)
static void BM_SELECT_100_INT_BINARY_PREPARE(benchmark::State& state) {
  ODBCConnection conn(NO_PS_CACHE);
  SQLHSTMT stmt;

  for (auto _ : state) {
    SQLAllocHandle(SQL_HANDLE_STMT, conn.dbc, &stmt);

    SQLRETURN ret = SQLPrepare(stmt, (SQLCHAR*)"SELECT * FROM test100", SQL_NTS);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "Prepare SELECT 100 int cols failed");
    }
    ret = SQLExecute(stmt);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "Execute SELECT 100 int cols failed");
    }

    SQLINTEGER values[100];
    if (SQLFetch(stmt) == SQL_SUCCESS) {
      for (int i = 0; i < 100; i++) {
        SQLGetData(stmt, i + 1, SQL_C_SLONG, &values[i], 0, NULL);
      }
    }

    // frees the server-side prepared statement too
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
  }

  state.SetLabel(OPERATION_PER_SECOND_LABEL);
  state.counters["Type"] = benchmark::Counter(1, benchmark::Counter::kAvgIterations);
}
BENCHMARK(BM_SELECT_100_INT_BINARY_PREPARE)->Threads(MAX_THREAD)->UseRealTime();

// Benchmark: SELECT 100 int cols - BINARY execute only (prepared once)
static void BM_SELECT_100_INT_BINARY(benchmark::State& state) {
  ODBCConnection conn;
  SQLHSTMT stmt;
  
  SQLAllocHandle(SQL_HANDLE_STMT, conn.dbc, &stmt);
  
  SQLRETURN ret = SQLPrepare(stmt, (SQLCHAR*)"SELECT * FROM test100", SQL_NTS);
  if (!SQL_SUCCEEDED(ret)) {
    check_error(stmt, SQL_HANDLE_STMT, "Prepare SELECT 100 int cols failed");
  }
  
  for (auto _ : state) {
    ret = SQLExecute(stmt);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "Execute SELECT 100 int cols failed");
    }
    
    SQLINTEGER values[100];
    if (SQLFetch(stmt) == SQL_SUCCESS) {
      for (int i = 0; i < 100; i++) {
        SQLGetData(stmt, i + 1, SQL_C_SLONG, &values[i], 0, NULL);
      }
    }
    
    SQLCloseCursor(stmt);
  }
  
  SQLFreeHandle(SQL_HANDLE_STMT, stmt);
  
  state.SetLabel(OPERATION_PER_SECOND_LABEL);
  state.counters["Type"] = benchmark::Counter(1, benchmark::Counter::kAvgIterations);
}
BENCHMARK(BM_SELECT_100_INT_BINARY)->Threads(MAX_THREAD)->UseRealTime();

// Benchmark: DO 1000 params - BINARY execute only (prepared and bound once, like the C benchmark)
static void BM_DO_1000_PARAMS_BINARY(benchmark::State& state) {
  ODBCConnection conn;
  SQLHSTMT stmt;

  SQLAllocHandle(SQL_HANDLE_STMT, conn.dbc, &stmt);

  std::string query = "DO ?";
  for (int i = 1; i < 1000; i++) {
    query += ",?";
  }
  SQLRETURN ret = SQLPrepare(stmt, (SQLCHAR*)query.c_str(), SQL_NTS);
  if (!SQL_SUCCEEDED(ret)) {
    check_error(stmt, SQL_HANDLE_STMT, "Prepare DO 1000 params failed");
  }

  SQLINTEGER params[1000];
  for (int i = 0; i < 1000; i++) {
    params[i] = i + 1;
    ret = SQLBindParameter(stmt, i + 1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER, 0, 0, &params[i], 0, NULL);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "Bind DO 1000 params failed");
    }
  }

  for (auto _ : state) {
    ret = SQLExecute(stmt);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "Execute DO 1000 params failed");
    }
  }

  SQLFreeHandle(SQL_HANDLE_STMT, stmt);

  state.SetLabel(OPERATION_PER_SECOND_LABEL);
  state.counters["Type"] = benchmark::Counter(1, benchmark::Counter::kAvgIterations);
}
BENCHMARK(BM_DO_1000_PARAMS_BINARY)->Threads(MAX_THREAD)->UseRealTime();

// Benchmark: batch of 100 inserts of a 100 chars value - BINARY, prepare then 100 executes (C "insert batch looping execute")
static void BM_BATCH_100_INSERT_BINARY(benchmark::State& state) {
  ODBCConnection conn(NO_PS_CACHE);
  SQLHSTMT stmt;

  std::string value = randomString(100);
  SQLLEN valueLen = (SQLLEN)value.length();

  for (auto _ : state) {
    SQLAllocHandle(SQL_HANDLE_STMT, conn.dbc, &stmt);

    SQLRETURN ret = SQLPrepare(stmt, (SQLCHAR*)"INSERT INTO perfTestTextBatch(t0) VALUES (?)", SQL_NTS);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "Prepare insert batch failed");
    }
    ret = SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR, value.length(), 0, (SQLPOINTER)value.c_str(), 0, &valueLen);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "Bind insert batch failed");
    }

    for (int i = 0; i < 100; i++) {
      ret = SQLExecute(stmt);
      if (!SQL_SUCCEEDED(ret)) {
        check_error(stmt, SQL_HANDLE_STMT, "Execute insert batch failed");
      }
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
  }

  state.SetLabel(OPERATION_PER_SECOND_LABEL);
  state.counters["Type"] = benchmark::Counter(1, benchmark::Counter::kAvgIterations);
}
BENCHMARK(BM_BATCH_100_INSERT_BINARY)->Threads(MAX_THREAD)->UseRealTime();

// Benchmark: batch of 100 inserts of a 100 chars value - BULK: parameter array of 100 rows (SQL_ATTR_PARAMSET_SIZE), one execute
// (the MariaDB ODBC driver sends it as a single bulk execution; registered for MariaDB only, see main)
static void BM_BATCH_100_INSERT_BULK(benchmark::State& state) {
  ODBCConnection conn;
  SQLHSTMT stmt;

  SQLAllocHandle(SQL_HANDLE_STMT, conn.dbc, &stmt);

  SQLRETURN ret = SQLPrepare(stmt, (SQLCHAR*)"INSERT INTO perfTestTextBatch(t0) VALUES (?)", SQL_NTS);
  if (!SQL_SUCCEEDED(ret)) {
    check_error(stmt, SQL_HANDLE_STMT, "Prepare insert bulk failed");
  }

  // column-wise parameter array: 100 values of rowSize bytes each, with their lengths
  std::string value = randomString(100);
  const size_t rowSize = value.length() + 1;
  std::vector<char> values(100 * rowSize);
  std::vector<SQLLEN> lengths(100);
  for (int i = 0; i < 100; i++) {
    memcpy(&values[i * rowSize], value.c_str(), rowSize);
    lengths[i] = (SQLLEN)value.length();
  }
  SQLSetStmtAttr(stmt, SQL_ATTR_PARAMSET_SIZE, (SQLPOINTER)(uintptr_t)100, 0);
  ret = SQLBindParameter(stmt, 1, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR, value.length(), 0, values.data(), (SQLLEN)rowSize, lengths.data());
  if (!SQL_SUCCEEDED(ret)) {
    check_error(stmt, SQL_HANDLE_STMT, "Bind insert bulk failed");
  }

  for (auto _ : state) {
    ret = SQLExecute(stmt);
    if (!SQL_SUCCEEDED(ret)) {
      check_error(stmt, SQL_HANDLE_STMT, "Execute insert bulk failed");
    }
  }

  SQLFreeHandle(SQL_HANDLE_STMT, stmt);

  state.SetLabel(OPERATION_PER_SECOND_LABEL);
  state.counters["Type"] = benchmark::Counter(1, benchmark::Counter::kAvgIterations);
}

int main(int argc, char** argv) {
  if (!IS_MYSQL) {
    benchmark::RegisterBenchmark("BM_BATCH_100_INSERT_BULK", BM_BATCH_100_INSERT_BULK)->Threads(MAX_THREAD)->UseRealTime();
  }
  benchmark::Initialize(&argc, argv);
  if (benchmark::ReportUnrecognizedArguments(argc, argv)) return 1;
  benchmark::RunSpecifiedBenchmarks();
  benchmark::Shutdown();
  return 0;
}
