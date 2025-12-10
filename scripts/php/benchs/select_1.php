<?php

return [
    'title' => 'select 1',
    'displaySql' => 'select 1',
    'benchFct' => function($conn) {
        $result = $conn->query('SELECT 1');
        $result->fetch_assoc();
    }
];
