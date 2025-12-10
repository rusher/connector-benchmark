<?php

return [
    'title' => 'Select 100 int cols',
    'displaySql' => 'select * from test100',
    'benchFct' => function($conn) {
        $result = $conn->query('select * from test100');
        $row = $result->fetch_assoc();
    }
];
