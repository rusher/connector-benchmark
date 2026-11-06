const Benchmark = require('benchmark');
const chalk = require('chalk');

let results;

//************************************************
// LOAD DRIVERS
//************************************************
const mariadb = require('../../repo/mariadb-connector-nodejs/promise');
let mysql, mysql2;
try {
  mysql = require('promise-mysql');
} catch (e) {}
try {
  mysql2 = require('mysql2/promise');
} catch (e) {}

//************************************************
// COMMON CONFIGURATION
//************************************************

let baseConfig = {
  user: 'root',
  database: 'bench',
  host: 'localhost',
  connectTimeout: 2000,
  port: 3306,
  rowsAsArray: true
};

if (process.env.TEST_DB_HOST) baseConfig['host'] = process.env.TEST_DB_HOST;
if (process.env.TEST_DB_USER) baseConfig['user'] = process.env.TEST_DB_USER;
if (process.env.TEST_DB_PASSWORD) baseConfig['password'] = process.env.TEST_DB_PASSWORD;
if (process.env.TEST_DB_DATABASE) baseConfig['database'] = process.env.TEST_DB_DATABASE;
if (process.env.TEST_DB_PORT) baseConfig['port'] = parseInt(process.env.TEST_DB_PORT, 10);
if (process.env.TEST_USE_SSL && process.env.TEST_USE_SSL === 'true') baseConfig['ssl'] = { rejectUnauthorized: false };
// Unix domain socket instead of TCP (socketPath takes precedence over host/port in mariadb, mysql2 and mysql)
if (process.env.TEST_DB_SOCKET) baseConfig['socketPath'] = process.env.TEST_DB_SOCKET;

const config = Object.assign({}, baseConfig, { trace: false });
console.log(config);
const minimumSamples = 300;

//************************************************
// bench suite
//************************************************
const createBenchSuite = async (bench, res) => {
  results = res;
  const reportData = [];
  const sources = await loadsources(bench.requiresPool, bench.requireExecute, bench.mariadbOnly, bench.poolSize);

  const suite = new Benchmark.Suite('test');
  suite.add('warmup', {
    defer: true,
    fn: bench.benchFct.bind(null, sources.mariadb, 'mariadb'),
    minSamples: minimumSamples
  });

  for (const [type, conn] of Object.entries(sources)) {
    suite.add({
      name: type,
      defer: true,
      fn: bench.benchFct.bind(null, conn, type),
      onComplete: conn.end.bind(conn),
      minSamples: minimumSamples
    });
  }

  suite.on('cycle', function (event) {
    //console.log(chalk.grey('    ' + String(event.target)));
    const type = event.target.name;
    const iteration = 1 / event.target.times.period;
    const variation = event.target.stats.rme;
    if (type !== 'warmup') {
      if (!results[bench.title]) results[bench.title] = [];
      results[bench.title].push({name: type, iteration: iteration, variation: variation, stats:event.target.stats});
      reportData.push({
        type: type,
        iteration: iteration,
        variation: variation
      });
      console.log(`'${bench.title}' ${type} ${Math.round(iteration)} ±${Math.round(variation*10)/10}%`);
    }
  });

  suite.on('complete', async function () {
    //logUtility.displayReport(reportData, bench.title, bench.displaySql);
    if (bench.end) {
      const conn = await mariadb.createConnection(config);
      await bench.end(conn);
      conn.end();
    }
  });

  return suite;
};

//************************************************
// Load connections / pools
//************************************************
const loadsources = async (requiresPool, requireExecute, mariadbOnly, poolSize) => {
  const sources = {};
  const connectionLimit = poolSize || 1;
  
  if (requiresPool == undefined || requiresPool === false) {
    if (mysql) {
      if (!mariadbOnly && (requireExecute == undefined || requireExecute === false)) {
        sources['mysql'] = await mysql.createConnection(Object.assign({}, config, { charset: 'utf8mb4' }));
      }
    }
    if (mysql2 && !mariadbOnly) {
      sources['mysql2'] = await mysql2.createConnection(Object.assign({}, config));
    }
    sources['mariadb'] = await mariadb.createConnection(Object.assign({}, config));
  } else {
    if (!mariadbOnly && mysql) {
      sources['mysql'] = await mysql.createPool(Object.assign({ connectionLimit: connectionLimit, charset: 'utf8mb4' }, config));
    }
    if (!mariadbOnly && mysql2) {
      sources['mysql2'] = mysql2.createPool(Object.assign({ connectionLimit: connectionLimit }, config));
    }
    sources['mariadb'] = mariadb.createPool(Object.assign({ connectionLimit: connectionLimit }, config));
  }

  if (!mariadbOnly && mysql2) {
    // specific to mysql2:
    // mysql2 use a metadata client parser, filling it like it would be in normal use
    const mysql2Source = sources['mysql2'];
    const wait = [];
    for (let i = 0; i < 15000; i++) {
      wait.push(mysql2Source.query("SELECT 1, 'b', ?", [i]));
    }
    await Promise.all(wait);
  }

  return sources;
};

module.exports = createBenchSuite;
