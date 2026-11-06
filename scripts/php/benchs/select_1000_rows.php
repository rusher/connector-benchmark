<?php

return [
    'title' => 'select 1000 rows',
    'displaySql' => 'select * from 1000rows',
    'benchFct' => function($conn) {
        $result = $conn->query('select * from 1000rows where 1 = 1');
        while ($row = $result->fetch_assoc()) {
            // Process row
        }
    }
];
