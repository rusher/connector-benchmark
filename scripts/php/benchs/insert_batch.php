<?php

$chars = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "\\Z", "😎", "🌶", "🎤", "🥂"];

function randomString($chars, $length) {
    $result = '';
    for ($i = 0; $i < $length; $i++) {
        $result .= $chars[random_int(0, count($chars) - 1)];
    }
    return $result;
}

// same data as other connectors, built outside the timed function
$value = randomString($chars, 100);

return [
    'title' => 'batch 100 insert of 100 chars',
    'displaySql' => 'insert into perfTestTextBatch(t0) values (?)',
    'benchFct' => function($conn) use ($value) {
        // mysqli has no batch API: prepare + 100 executes, like C "insert batch looping execute"
        $stmt = $conn->prepare('insert into perfTestTextBatch(t0) values (?)');
        $stmt->bind_param('s', $value);
        for ($i = 0; $i < 100; $i++) {
            $stmt->execute();
        }
        $stmt->close();
    }
];
