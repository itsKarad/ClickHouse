SET use_with_fill_by_sorting_prefix = 1;

SELECT x, g
FROM values('x UInt64, g UInt64', (3, 0), (3, 1))
ORDER BY tuple(tuple(x)), g WITH FILL FROM 0 TO 3;

SELECT x, tuple(x) AS t, g
FROM values('x UInt64, g UInt64', (3, 0), (3, 1))
ORDER BY tuple(tuple(x)), g WITH FILL FROM 0 TO 3;

SELECT x, y, g
FROM values('x UInt64, y UInt64, g UInt64', (3, 4, 0), (3, 5, 0), (2, 6, 0))
ORDER BY tuple(tuple(x), tuple(tuple(y))) DESC, g WITH FILL FROM 0 TO 2;
