<?php

return [
    'title' => 'do 1000 parameters',
    'displaySql' => 'DO ?,?,?... (1000 params)',
    'benchFct' => function($conn) {
        // Build query with 1000 placeholders
        $placeholders = implode(',', array_fill(0, 1000, '?'));
        $sql = "DO $placeholders";
        
        $stmt = $conn->prepare($sql);
        
        // Bind 1000 integer parameters
        $types = str_repeat('i', 1000);
        $params = range(1, 1000);
        $stmt->bind_param($types, ...$params);
        
        $stmt->execute();
        $stmt->close();
    }
];
