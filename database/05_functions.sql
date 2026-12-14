CREATE FUNCTION fn_estimate_fare(meters BIGINT UNSIGNED)
RETURNS DECIMAL(8,2) READS SQL DATA
RETURN IF(meters=0,0,(SELECT fare_yuan FROM fare_rules
  WHERE min_distance_m<=meters ORDER BY min_distance_m DESC LIMIT 1));
