CREATE INDEX idx_station_name ON stations(station_name);
CREATE INDEX idx_ls_station ON line_stations(station_id,line_id);
CREATE INDEX idx_ls_code ON line_stations(display_code);
CREATE INDEX idx_interruptions_window ON service_interruptions(segment_id,is_cancelled,start_time,end_time);
CREATE INDEX idx_history_user_time ON route_history(user_id,query_time);
CREATE INDEX idx_history_trend ON route_history(query_time,origin_station_id);
CREATE INDEX idx_logs_operator_time ON operation_logs(operator_id,created_at);
