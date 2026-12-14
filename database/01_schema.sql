CREATE TABLE network_version (
  id TINYINT UNSIGNED PRIMARY KEY CHECK (id=1),
  version_no BIGINT UNSIGNED NOT NULL DEFAULT 1 CHECK(version_no>0),
  updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
INSERT INTO network_version(id) VALUES (1);

CREATE TABLE `lines` (
  line_id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  line_code VARCHAR(32) NOT NULL UNIQUE,
  line_name VARCHAR(64) NOT NULL,
  color_hex CHAR(7) NOT NULL CHECK (color_hex REGEXP '^#[0-9a-fA-F]{6}$'),
  is_loop TINYINT NOT NULL DEFAULT 0 CHECK(is_loop IN (0,1)),
  is_active TINYINT NOT NULL DEFAULT 1 CHECK(is_active IN (0,1)),
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE stations (
  station_id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  station_code VARCHAR(32) NOT NULL UNIQUE,
  station_name VARCHAR(100) NOT NULL,
  longitude DECIMAL(10,7) CHECK (longitude BETWEEN -180 AND 180),
  latitude DECIMAL(9,7) CHECK (latitude BETWEEN -90 AND 90),
  district VARCHAR(64),
  map_x DECIMAL(9,3) CHECK(map_x BETWEEN 0 AND 2000),
  map_y DECIMAL(9,3) CHECK(map_y BETWEEN 0 AND 1838),
  CHECK ((map_x IS NULL) = (map_y IS NULL)),
  description VARCHAR(512),
  facilities TEXT,
  is_active TINYINT NOT NULL DEFAULT 1 CHECK(is_active IN (0,1)),
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE line_stations (
  line_station_id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  line_id BIGINT UNSIGNED NOT NULL,
  station_id BIGINT UNSIGNED NOT NULL,
  station_order INT UNSIGNED NOT NULL CHECK(station_order>0),
  display_code VARCHAR(32) NOT NULL,
  is_active TINYINT NOT NULL DEFAULT 1 CHECK(is_active IN (0,1)),
  UNIQUE(line_id,station_id),
  UNIQUE(line_id,station_order),
  UNIQUE(line_id,display_code),
  FOREIGN KEY (line_id) REFERENCES `lines`(line_id),
  FOREIGN KEY (station_id) REFERENCES stations(station_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE segments (
  segment_id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  from_line_station_id BIGINT UNSIGNED NOT NULL,
  to_line_station_id BIGINT UNSIGNED NOT NULL,
  distance_m INT UNSIGNED NOT NULL CHECK(distance_m>0),
  distance_source VARCHAR(255),
  run_time_sec INT UNSIGNED NOT NULL CHECK(run_time_sec>0),
  time_source VARCHAR(255),
  is_active TINYINT NOT NULL DEFAULT 1 CHECK(is_active IN (0,1)),
  CHECK(from_line_station_id<>to_line_station_id),
  UNIQUE(from_line_station_id,to_line_station_id),
  FOREIGN KEY (from_line_station_id) REFERENCES line_stations(line_station_id),
  FOREIGN KEY (to_line_station_id) REFERENCES line_stations(line_station_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE transfers (
  transfer_id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  from_line_station_id BIGINT UNSIGNED NOT NULL,
  to_line_station_id BIGINT UNSIGNED NOT NULL,
  transfer_time_sec INT UNSIGNED NOT NULL CHECK(transfer_time_sec>0),
  note VARCHAR(255),
  time_source VARCHAR(255),
  is_active TINYINT NOT NULL DEFAULT 1 CHECK(is_active IN (0,1)),
  CHECK(from_line_station_id<>to_line_station_id),
  UNIQUE(from_line_station_id,to_line_station_id),
  FOREIGN KEY (from_line_station_id) REFERENCES line_stations(line_station_id),
  FOREIGN KEY (to_line_station_id) REFERENCES line_stations(line_station_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE users (
  user_id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  username VARCHAR(64) NOT NULL UNIQUE,
  password_hash VARCHAR(255) NOT NULL,
  role VARCHAR(16) NOT NULL DEFAULT 'USER' CHECK(role IN ('ADMIN','USER')),
  is_active TINYINT NOT NULL DEFAULT 1 CHECK(is_active IN (0,1)),
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE service_interruptions (
  interruption_id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  segment_id BIGINT UNSIGNED NOT NULL,
  start_time DATETIME NOT NULL,
  end_time DATETIME NOT NULL,
  reason VARCHAR(255) NOT NULL,
  is_cancelled TINYINT NOT NULL DEFAULT 0 CHECK(is_cancelled IN (0,1)),
  created_by BIGINT UNSIGNED NOT NULL,
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CHECK(end_time>start_time),
  FOREIGN KEY (segment_id) REFERENCES segments(segment_id),
  FOREIGN KEY (created_by) REFERENCES users(user_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE fare_rules (
  min_distance_m INT UNSIGNED PRIMARY KEY,
  fare_yuan DECIMAL(8,2) NOT NULL CHECK(fare_yuan>=0),
  updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE route_history (
  history_id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  user_id BIGINT UNSIGNED NOT NULL,
  origin_station_id BIGINT UNSIGNED NOT NULL,
  destination_station_id BIGINT UNSIGNED NOT NULL,
  strategy VARCHAR(16) NOT NULL CHECK(strategy IN ('DISTANCE','TIME','TRANSFER')),
  algorithm VARCHAR(16) NOT NULL CHECK(algorithm IN ('DIJKSTRA','FLOYD')),
  result_status VARCHAR(16) NOT NULL CHECK(result_status IN ('SUCCESS','UNREACHABLE')),
  total_distance_m INT UNSIGNED,
  total_time_sec INT UNSIGNED,
  transfer_count INT UNSIGNED,
  estimated_fare DECIMAL(8,2) CHECK(estimated_fare>=0),
  network_version_no BIGINT UNSIGNED NOT NULL,
  query_time DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CHECK((result_status='SUCCESS' AND total_distance_m IS NOT NULL AND total_time_sec IS NOT NULL AND transfer_count IS NOT NULL AND estimated_fare IS NOT NULL)
     OR (result_status='UNREACHABLE' AND total_distance_m IS NULL AND total_time_sec IS NULL AND transfer_count IS NULL AND estimated_fare IS NULL)),
  FOREIGN KEY (user_id) REFERENCES users(user_id),
  FOREIGN KEY (origin_station_id) REFERENCES stations(station_id),
  FOREIGN KEY (destination_station_id) REFERENCES stations(station_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE favorites (
  favorite_id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  user_id BIGINT UNSIGNED NOT NULL,
  origin_station_id BIGINT UNSIGNED NOT NULL,
  destination_station_id BIGINT UNSIGNED NOT NULL,
  strategy VARCHAR(16) NOT NULL CHECK(strategy IN ('DISTANCE','TIME','TRANSFER')),
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CHECK(origin_station_id<>destination_station_id),
  UNIQUE(user_id,origin_station_id,destination_station_id,strategy),
  FOREIGN KEY (user_id) REFERENCES users(user_id),
  FOREIGN KEY (origin_station_id) REFERENCES stations(station_id),
  FOREIGN KEY (destination_station_id) REFERENCES stations(station_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
CREATE TABLE operation_logs (
  log_id BIGINT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
  operator_id BIGINT UNSIGNED NOT NULL,
  operation_type VARCHAR(32) NOT NULL,
  target_table VARCHAR(32) NOT NULL,
  target_id VARCHAR(64) NOT NULL,
  change_detail JSON NOT NULL,
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  FOREIGN KEY (operator_id) REFERENCES users(user_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
