<?php

return [
    'title' => 'select 1000 rows',
    'displaySql' => 'select * from test100 LIMIT 1000',
    'benchFct' => function($conn) {
        $result = $conn->query('SELECT seq, \'abcdefghijabcdefghijabcdefghijaa\' FROM seq_1_to_1000');
        while ($row = $result->fetch_assoc()) {
            // Process row
        }
    }
];
