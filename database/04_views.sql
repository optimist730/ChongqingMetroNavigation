CREATE VIEW v_line_station_detail AS
SELECT ls.*,l.line_name,l.color_hex,l.is_loop,s.station_name,s.station_code,
       (ls.is_active AND s.is_active AND l.is_active) AS available
FROM line_stations ls JOIN stations s USING(station_id) JOIN `lines` l USING(line_id);

CREATE VIEW v_segments AS
SELECT e.*,a.line_id,a.station_id AS from_station,b.station_id AS to_station,
       (e.is_active AND a.available AND b.available) AS available,
       EXISTS(SELECT 1 FROM service_interruptions i WHERE i.segment_id=e.segment_id
          AND i.is_cancelled=0 AND i.start_time<=UTC_TIMESTAMP() AND UTC_TIMESTAMP()<i.end_time) AS interrupted
FROM segments e JOIN v_line_station_detail a ON a.line_station_id=e.from_line_station_id
JOIN v_line_station_detail b ON b.line_station_id=e.to_line_station_id;

CREATE VIEW v_transfers AS
SELECT t.*,a.station_id,a.line_id AS from_line_id,b.line_id AS to_line_id,
       (t.is_active AND a.available AND b.available) AS available
FROM transfers t JOIN v_line_station_detail a ON a.line_station_id=t.from_line_station_id
JOIN v_line_station_detail b ON b.line_station_id=t.to_line_station_id;

CREATE VIEW v_routing_edges AS
SELECT segment_id AS edge_id,from_line_station_id,to_line_station_id,'ride' AS edge_type,
       distance_m,run_time_sec AS time_sec,0 AS transfer_count
FROM v_segments WHERE available=1 AND interrupted=0
UNION ALL
SELECT transfer_id,from_line_station_id,to_line_station_id,'transfer',0,transfer_time_sec,1
FROM v_transfers WHERE available=1;
