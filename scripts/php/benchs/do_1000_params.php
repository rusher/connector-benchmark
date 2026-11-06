<?php

return [
    'title' => 'do 1000 parameters',
    'displaySql' => 'DO ?,?,?... (1000 params)',
    'benchFct' => function($conn) {
        // Statement prepared once per connection: execute only, like other connectors
        // (keeps a reference to the connection: comparing object ids could match a new connection)
        static $stmt = null, $stmtConn = null;
        if ($stmtConn !== $conn) {
            // Build query with 1000 placeholders
            $stmt = $conn->prepare('DO ' . implode(',', array_fill(0, 1000, '?')));
            $stmtConn = $conn;
        }

        // Bind 1000 integer parameters
        $params = range(1, 1000);
        $stmt->bind_param(str_repeat('i', 1000), ...$params);

        $stmt->execute();
    }
];
