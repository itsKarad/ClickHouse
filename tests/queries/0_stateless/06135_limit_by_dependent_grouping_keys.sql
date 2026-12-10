SET group_by_use_nulls = 0;
SET optimize_limit_by_function_keys = 1;

SELECT number AS a, a + 1 AS b, count()
FROM numbers(2)
GROUP BY a, b WITH ROLLUP
ORDER BY ALL
LIMIT 1 BY a, b;

SELECT number AS a, a + 1 AS b, count()
FROM numbers(2)
GROUP BY a, b WITH CUBE
ORDER BY ALL
LIMIT 1 BY a, b;

SELECT number AS a, a + 1 AS b, count()
FROM numbers(2)
GROUP BY GROUPING SETS ((a, b), (a), ())
ORDER BY ALL
LIMIT 1 BY a, b;
