DELIMITER //
CREATE PROCEDURE sp_create_interruption(IN edge_id BIGINT UNSIGNED, IN begins DATETIME, IN ends DATETIME,
    IN explanation VARCHAR(255), IN actor BIGINT UNSIGNED)
BEGIN
  IF ends<=begins OR ends<=UTC_TIMESTAMP() OR TRIM(explanation)='' OR NOT EXISTS
    (SELECT 1 FROM v_segments WHERE segment_id=edge_id AND available=1) THEN
    SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='请检查区间状态和停运起止时间';
  END IF;
  INSERT INTO service_interruptions(segment_id,start_time,end_time,reason,created_by)
    VALUES(edge_id,begins,ends,explanation,actor);
END//

-- A、B 按站序排列。创建物理站、版本锁和审计由外层事务负责。
CREATE PROCEDURE sp_insert_station_between(
  IN lid BIGINT UNSIGNED, IN a BIGINT UNSIGNED, IN b BIGINT UNSIGNED, IN sid BIGINT UNSIGNED,
  IN code_value VARCHAR(32), IN ac INT, IN ac_sec INT, IN ca INT, IN ca_sec INT,
  IN cb INT, IN cb_sec INT, IN bc INT, IN bc_sec INT)
BEGIN
  DECLARE pos INT;
  DECLARE c BIGINT UNSIGNED;
  SELECT station_order INTO pos FROM v_line_station_detail
    WHERE line_station_id=a AND line_id=lid AND is_loop=0 AND available=1;
  IF pos IS NULL OR NOT EXISTS (SELECT 1 FROM v_line_station_detail
      WHERE line_station_id=b AND line_id=lid AND station_order=pos+1 AND available=1)
      OR NOT EXISTS (SELECT 1 FROM stations WHERE station_id=sid AND is_active=1)
      OR EXISTS (SELECT 1 FROM line_stations WHERE station_id=sid AND line_id=lid)
      OR LEAST(ac,ca,cb,bc,ac_sec,ca_sec,cb_sec,bc_sec)<=0 THEN
    SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='需选择非环线相邻站和未归属该线的启用车站';
  END IF;
  IF (SELECT COUNT(*) FROM segments WHERE is_active=1 AND
      ((from_line_station_id=a AND to_line_station_id=b) OR (from_line_station_id=b AND to_line_station_id=a)))<>2
    OR EXISTS (SELECT 1 FROM service_interruptions i JOIN segments s USING(segment_id)
      WHERE i.is_cancelled=0 AND i.end_time>UTC_TIMESTAMP() AND
      ((s.from_line_station_id=a AND s.to_line_station_id=b) OR (s.from_line_station_id=b AND s.to_line_station_id=a))) THEN
    SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT='区间缺少双向连接或仍有当前、未来停运安排';
  END IF;
  UPDATE line_stations SET station_order=station_order+1
    WHERE line_id=lid AND station_order>pos ORDER BY station_order DESC;
  INSERT INTO line_stations(line_id,station_id,station_order,display_code) VALUES(lid,sid,pos+1,code_value);
  SET c=LAST_INSERT_ID();
  UPDATE segments SET is_active=0 WHERE
    (from_line_station_id=a AND to_line_station_id=b) OR (from_line_station_id=b AND to_line_station_id=a);
  INSERT INTO segments(from_line_station_id,to_line_station_id,distance_m,run_time_sec,distance_source,time_source)
    VALUES (a,c,ac,ac_sec,'插站录入','插站录入'),(c,a,ca,ca_sec,'插站录入','插站录入'),
           (c,b,cb,cb_sec,'插站录入','插站录入'),(b,c,bc,bc_sec,'插站录入','插站录入');
END//
DELIMITER ;
