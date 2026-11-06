using System;
using System.Collections.Generic;
using System.Data.Common;
using System.Text;
using System.Threading.Tasks;
using BenchmarkDotNet.Attributes;
using BenchmarkDotNet.Columns;
using BenchmarkDotNet.Configs;
using BenchmarkDotNet.Diagnosers;
using BenchmarkDotNet.Environments;
using BenchmarkDotNet.Exporters;
using BenchmarkDotNet.Exporters.Json;
using BenchmarkDotNet.Jobs;
using BenchmarkDotNet.Running;
using BenchmarkDotNet.Validators;
using MySqlConnector;
using MySql.Data.MySqlClient;

namespace Benchmark;

class Program
{
    static void Main()
    {
        var customConfig = ManualConfig
            .Create(DefaultConfig.Instance)
            .AddValidator(JitOptimizationsValidator.FailOnError)
            .AddDiagnoser(MemoryDiagnoser.Default)
            .AddColumn(StatisticColumn.AllStatistics)
            .AddJob(Job.Default) // runtime of the host (net10.0, see Benchmark.csproj)
            .AddExporter(JsonExporter.Brief);

        var summary = BenchmarkRunner.Run<MySqlClient>(customConfig);
        Console.WriteLine(summary);
    }
}

public class MySqlClient
{


    [Params("MySql.Data", "MySqlConnector")]
    public string Library { get; set; }

    [GlobalSetup]
    public void GlobalSetup()
    {
        var mySqlData = new MySql.Data.MySqlClient.MySqlConnection(s_connectionString);
        mySqlData.Open();
        m_connections.Add("MySql.Data", mySqlData);

        var mySqlConnector = new MySqlConnector.MySqlConnection(s_connectionString);
        mySqlConnector.Open();
        m_connections.Add("MySqlConnector", mySqlConnector);

        Connection = m_connections[Library];

        // binary benchmarks: commands prepared once, then only executed, like other connectors
        // (MySql.Data has no per-connection prepared statement cache: Prepare() on a new command re-prepares).
        // They use their own connection: MySqlConnector executes any command whose SQL has been prepared
        // on a connection as a prepared statement, which would turn text benchmarks into binary ones.
        m_preparedConnection = Library == "MySql.Data"
            ? new MySql.Data.MySqlClient.MySqlConnection(s_connectionString)
            : new MySqlConnector.MySqlConnection(s_connectionString);
        m_preparedConnection.Open();

        m_select100Prepared = m_preparedConnection.CreateCommand();
        m_select100Prepared.CommandText = "select * FROM test100";
        m_select100Prepared.Prepare();

        m_select1000Prepared = m_preparedConnection.CreateCommand();
        m_select1000Prepared.CommandText = "select * from 1000rows where 1 = ?";
        AddParameter(m_select1000Prepared, 1);
        m_select1000Prepared.Prepare();

        m_do1000Prepared = m_preparedConnection.CreateCommand();
        m_do1000Prepared.CommandText = do1000Param;
        for (int i = 1; i <= 1000; i++) {
          AddParameter(m_do1000Prepared, i);
        }
        m_do1000Prepared.Prepare();
    }

    [GlobalCleanup]
    public void GlobalCleanup()
    {
        m_select100Prepared?.Dispose();
        m_select1000Prepared?.Dispose();
        m_do1000Prepared?.Dispose();
        m_preparedConnection?.Dispose();
        foreach (var connection in m_connections.Values)
            connection.Dispose();
        m_connections.Clear();
        MySqlConnector.MySqlConnection.ClearAllPools();
        MySql.Data.MySqlClient.MySqlConnection.ClearAllPools();
    }

    private static String do1000Param;
    static MySqlClient()
    {
        StringBuilder sb = new StringBuilder("do ?");
        for (int i = 1; i < 1000; i++) {
            sb.Append(",?");
        }
        do1000Param = sb.ToString();
    }

    [Benchmark]
    public async Task<int> ExecuteDo1()
    {
        using var cmd = Connection.CreateCommand();
        cmd.CommandText = "do 1";
        return await cmd.ExecuteNonQueryAsync();
    }

    [Benchmark]
    public async Task<int> Select1()
    {
        using var cmd = Connection.CreateCommand();
        cmd.CommandText = "Select 1";
        return (int) await cmd.ExecuteScalarAsync();
    }



    [Benchmark]
    public async Task<int[]> Select100ColText()
    {
        using var cmd = Connection.CreateCommand();
        cmd.CommandText = "select * FROM test100";
        using var reader = await cmd.ExecuteReaderAsync();
        int[] val = new int[100];
        await reader.ReadAsync();
        for (int i = 0; i < 100; i++) {
            val[i] = reader.GetInt32(i);
        }
        return val;
    }

    [Benchmark]
    public async Task<int[]> Select100ColBinary()
    {
        using var reader = await m_select100Prepared.ExecuteReaderAsync();
        int[] val = new int[100];
        await reader.ReadAsync();
        for (int i = 0; i < 100; i++) {
            val[i] = reader.GetInt32(i);
        }
        return val;
    }


    [Benchmark]
    public async Task<int> Select1000rowsText()
    {
        using var cmd = Connection.CreateCommand();
        cmd.CommandText = "select * from 1000rows where 1 = ?";
        AddParameter(cmd, 1);
        return await Read1000rows(cmd);
    }

    [Benchmark]
    public async Task<int> Select1000rowsBinary()
    {
        m_select1000Prepared.Parameters[0].Value = 1;
        return await Read1000rows(m_select1000Prepared);
    }

    private static async Task<int> Read1000rows(DbCommand cmd)
    {
        using var reader = await cmd.ExecuteReaderAsync();
        int val = 0;
        while (await reader.ReadAsync())
        {
            val = reader.GetInt32(0);
            reader.GetString(1);
        }
        return val;
    }

    [Benchmark]
    public async Task<int> ExecuteDo1000Param()
    {
        using var cmd = Connection.CreateCommand();
        cmd.CommandText = do1000Param;
        for (int i = 1; i <= 1000; i++) {
          AddParameter(cmd, i);
        }
        return await cmd.ExecuteNonQueryAsync();
    }

    [Benchmark]
    public async Task<int> ExecuteDo1000PrepareParam()
    {
        for (int i = 0; i < 1000; i++) {
          m_do1000Prepared.Parameters[i].Value = i + 1;
        }
        return await m_do1000Prepared.ExecuteNonQueryAsync();
    }

    // generic parameter creation, so each benchmark runs the same code with both libraries
    private static void AddParameter(DbCommand cmd, object value)
    {
        var param = cmd.CreateParameter();
        param.Value = value;
        cmd.Parameters.Add(param);
    }

    private DbConnection Connection { get; set; }
    private DbConnection m_preparedConnection;
    private DbCommand m_select100Prepared;
    private DbCommand m_select1000Prepared;
    private DbCommand m_do1000Prepared;

    // Connection string from environment variables
    static string s_connectionString = BuildConnectionString();
    
    static string BuildConnectionString()
    {
        var host = Environment.GetEnvironmentVariable("TEST_DB_HOST") ?? "127.0.0.1";
        var port = Environment.GetEnvironmentVariable("TEST_DB_PORT") ?? "3306";
        var user = Environment.GetEnvironmentVariable("TEST_DB_USER") ?? "root";
        var password = Environment.GetEnvironmentVariable("TEST_DB_PASSWORD") ?? "";
        var database = Environment.GetEnvironmentVariable("TEST_DB_DATABASE") ?? "bench";
        var sslMode = Environment.GetEnvironmentVariable("TEST_USE_SSL") == "true" ? "Required" : "Disabled";
        
        // TEST_DB_SOCKET set: Unix domain socket instead of TCP ("protocol=unix" with the socket path as server, understood by both MySqlConnector and MySql.Data)
        var socket = Environment.GetEnvironmentVariable("TEST_DB_SOCKET");
        var serverPart = string.IsNullOrEmpty(socket) ? $"server={host};port={port}" : $"server={socket};protocol=unix";
        var connStr = $"{serverPart};user id={user};ssl mode={sslMode};Use Affected Rows=true;Connection Reset=false;Default Command Timeout=0;AutoEnlist=false;database={database};";
        if (!string.IsNullOrEmpty(password))
        {
            connStr += $"password={password};";
        }
        return connStr;
    }

    Dictionary<string, DbConnection> m_connections = new Dictionary<string, DbConnection>();
}
