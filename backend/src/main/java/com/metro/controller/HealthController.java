package com.metro.controller;

import com.metro.mapper.HealthMapper;
import java.util.Map;
import org.springframework.dao.DataAccessException;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.RestController;

@RestController
public class HealthController {
    private final HealthMapper mapper;

    public HealthController(HealthMapper mapper) {
        this.mapper = mapper;
    }

    @GetMapping("/api/health")
    public Map<String, String> health() {
        return Map.of("service", "metro-backend", "status", "UP");
    }

    @GetMapping("/api/health/db")
    public ResponseEntity<Map<String, String>> database() {
        try {
            if (mapper.isProjectDatabase()) {
                return ResponseEntity.ok(Map.of("status", "UP"));
            }
        } catch (DataAccessException unavailable) {
            // Never send JDBC connection details to the browser.
        }
        return ResponseEntity.status(503).body(Map.of("status", "DOWN"));
    }
}
