CREATE TRIGGER trg_lines_insert AFTER INSERT ON `lines`
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_lines_update AFTER UPDATE ON `lines`
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_lines_delete AFTER DELETE ON `lines`
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_stations_insert AFTER INSERT ON stations
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_stations_update AFTER UPDATE ON stations
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_stations_delete AFTER DELETE ON stations
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_line_stations_insert AFTER INSERT ON line_stations
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_line_stations_update AFTER UPDATE ON line_stations
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_line_stations_delete AFTER DELETE ON line_stations
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_segments_insert AFTER INSERT ON segments
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_segments_update AFTER UPDATE ON segments
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_segments_delete AFTER DELETE ON segments
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_transfers_insert AFTER INSERT ON transfers
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_transfers_update AFTER UPDATE ON transfers
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_transfers_delete AFTER DELETE ON transfers
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_service_interruptions_insert AFTER INSERT ON service_interruptions
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_service_interruptions_update AFTER UPDATE ON service_interruptions
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_service_interruptions_delete AFTER DELETE ON service_interruptions
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_fare_rules_insert AFTER INSERT ON fare_rules
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_fare_rules_update AFTER UPDATE ON fare_rules
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
CREATE TRIGGER trg_fare_rules_delete AFTER DELETE ON fare_rules
FOR EACH ROW UPDATE network_version SET version_no=version_no+1 WHERE id=1;
