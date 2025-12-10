<?php

return [
    'title' => 'batch 100 insert of 100 chars',
    'displaySql' => 'insert into perfTestTextBatch(t0) values (?)',
    'benchFct' => function($conn) {
        $conn->query('TRUNCATE perfTestTextBatch');
        
        $stmt = $conn->prepare('insert into perfTestTextBatch(t0) values (?)');
        $value = str_repeat('a', 100);
        
        $stmt->bind_param('s', $value);
        
        for ($i = 0; $i < 100; $i++) {
            $stmt->execute();
        }
        
        $stmt->close();
    }
];
