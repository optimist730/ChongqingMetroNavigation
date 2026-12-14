package com.metro.controller;

import java.sql.SQLException;
import java.util.Map;
import org.springframework.web.bind.annotation.*;
import org.springframework.http.ResponseEntity;
import org.springframework.dao.*;
import org.springframework.web.server.ResponseStatusException;

@RestControllerAdvice
public class Errors {
    @ExceptionHandler(ResponseStatusException.class)
    ResponseEntity<?> status(ResponseStatusException ex) {
        return ResponseEntity.status(ex.getStatusCode()).body(Map.of("error",ex.getReason()));
    }
    @ExceptionHandler(IllegalArgumentException.class)
    ResponseEntity<?> invalid(IllegalArgumentException ex) {
        return ResponseEntity.badRequest().body(Map.of("error",ex.getMessage()));
    }
    @ExceptionHandler(DataAccessException.class)
    ResponseEntity<?> database(DataAccessException ex) {
        String msg = ex instanceof DuplicateKeyException ? "编号、账号或关联已经存在" : "数据操作失败，请检查输入和数据库连接";
        if (ex.getMostSpecificCause() instanceof SQLException sql && "45000".equals(sql.getSQLState())) msg=sql.getMessage();
        return ResponseEntity.status(409).body(Map.of("error",msg));
    }
}
