<?php

// Configuration from environment variables
$host = getenv('TEST_DB_HOST') ?: 'localhost';
$port = getenv('TEST_DB_PORT') ?: 3306;
$database = getenv('TEST_DB_DATABASE') ?: 'bench';
$user = getenv('TEST_DB_USER') ?: 'root';
$password = getenv('TEST_DB_PASSWORD') ?: '';
// Unix domain socket instead of TCP (mysqli only uses the socket when host is 'localhost')
$socket = getenv('TEST_DB_SOCKET') ?: null;
if ($socket) { $host = 'localhost'; }

// Benchmark configuration
$warmupIterations = 100;
$benchmarkIterations = 1000;
$repetitions = 30;

// Benchmark files
$benchmarks = [
    'benchs/do_1.php',
    'benchs/select_1.php',
    'benchs/select_1000_rows.php',
    'benchs/select_100_int_cols.php',
    'benchs/do_1000_params.php',
    'benchs/insert_batch.php',
];

// Results array
$results = ['benchmarks' => []];

echo "Starting PHP benchmarks...\n";
echo "Connecting to $user@$host:$port/$database" . ($socket ? " via socket $socket" : "") . "\n\n";

foreach ($benchmarks as $benchmarkFile) {
    if (!file_exists($benchmarkFile)) {
        echo "Warning: Benchmark file not found: $benchmarkFile\n";
        continue;
    }
    
    $benchmark = require $benchmarkFile;
    $title = $benchmark['title'];
    $benchFct = $benchmark['benchFct'];
    
    echo "Running: $title\n";
    
    $allTimes = [];
    
    for ($rep = 0; $rep < $repetitions; $rep++) {
        // Create fresh connection for each repetition
        $conn = new mysqli($host, $user, $password, $database, $port, $socket);
        
        if ($conn->connect_error) {
            die("Connection failed: " . $conn->connect_error);
        }
        
        // Warmup
        for ($i = 0; $i < $warmupIterations; $i++) {
            try {
                $benchFct($conn);
            } catch (Exception $e) {
                echo "Warmup error: " . $e->getMessage() . "\n";
            }
        }
        
        // Actual benchmark
        $startTime = microtime(true);
        
        for ($i = 0; $i < $benchmarkIterations; $i++) {
            try {
                $benchFct($conn);
            } catch (Exception $e) {
                echo "Benchmark error: " . $e->getMessage() . "\n";
            }
        }
        
        $endTime = microtime(true);
        $totalTime = ($endTime - $startTime) * 1000000; // Convert to microseconds
        $avgTime = $totalTime / $benchmarkIterations;
        
        $allTimes[] = $avgTime;
        
        $conn->close();
    }
    
    // Calculate statistics
    sort($allTimes);
    $median = $allTimes[intval($repetitions / 2)];
    $mean = array_sum($allTimes) / count($allTimes);
    
    // Calculate standard deviation
    $variance = 0;
    foreach ($allTimes as $time) {
        $variance += pow($time - $mean, 2);
    }
    $stddev = sqrt($variance / count($allTimes));
    
    // Operations per second
    $opsPerSecond = 1000000 / $median;
    
    echo sprintf("  Median: %.2f µs, Mean: %.2f µs, StdDev: %.2f µs, Ops/sec: %.0f\n", 
                 $median, $mean, $stddev, $opsPerSecond);
    
    // Store result in Google Benchmark format
    $results['benchmarks'][] = [
        'name' => $title . '/TEXT',
        'run_name' => $title,
        'run_type' => 'iteration',
        'repetitions' => $repetitions,
        'repetition_index' => 0,
        'threads' => 1,
        'iterations' => $benchmarkIterations,
        'real_time' => $median,
        'cpu_time' => $median,
        'time_unit' => 'us',
        'operation per seconds' => $opsPerSecond,
    ];
}

// Write results to JSON file
$outputFile = $argv[1] ?? '../../bench_results_php.json';
file_put_contents($outputFile, json_encode($results, JSON_PRETTY_PRINT));

echo "\nBenchmark complete. Results written to: $outputFile\n";
