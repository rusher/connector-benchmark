<?php

return [
    'title' => 'do 1',
    'displaySql' => 'do 1',
    'benchFct' => function($conn) {
        $conn->query('do 1');
    }
];
