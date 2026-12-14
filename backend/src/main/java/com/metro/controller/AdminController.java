package com.metro.controller;

import com.metro.config.Access;
import com.metro.service.Administration;
import jakarta.servlet.http.HttpServletRequest;
import java.util.*;
import org.springframework.web.bind.annotation.*;
import static com.metro.common.Fields.*;

@RestController
@RequestMapping("/api/admin")
public class AdminController {
    private final Administration service;
    private final Access access;
    public AdminController(Administration service, Access access) { this.service=service; this.access=access; }

    @GetMapping("/{kind}")
    public Object list(HttpServletRequest req,@PathVariable String kind,@RequestParam(defaultValue="0") int page) {
        access.requireAdmin(req);
        return service.list(kind,page);
    }
    @PostMapping("/{kind}")
    public Object add(HttpServletRequest req,@PathVariable String kind,@RequestBody Map<String,Object> body) {
        long actor=access.requireAdmin(req);
        if (kind.equals("interruptions")) return service.interrupt(actor,body);
        return service.save(actor,kind,null,body,false);
    }
    @PutMapping("/{kind}/{id}")
    public Object update(HttpServletRequest req,@PathVariable String kind,@PathVariable long id,@RequestBody Map<String,Object> body) {
        long actor=access.requireAdmin(req);
        if (kind.equals("users")) {
            require(body.get("enabled") instanceof Boolean,"请选择启用状态");
            return service.user(actor,id,flag(body,"enabled"));
        }
        return service.save(actor,kind,id,body,false);
    }
    @DeleteMapping("/{kind}/{id}")
    public Object disable(HttpServletRequest req,@PathVariable String kind,@PathVariable long id,
                           @RequestBody(required=false) Map<String,Object> body) {
        return service.save(access.requireAdmin(req),kind,id,body==null?Map.of():body,true);
    }
    @PostMapping("/line-stations/insert-between")
    public Object insert(HttpServletRequest req,@RequestBody Map<String,Object> body) {
        return service.insert(access.requireAdmin(req),body);
    }
    @PutMapping("/interruptions/{id}/cancel")
    public Object cancel(HttpServletRequest req,@PathVariable long id) {
        return service.cancel(access.requireAdmin(req),id);
    }
    @PutMapping("/fare-rules")
    public Object fares(HttpServletRequest req,@RequestBody List<Map<String,Object>> rules) {
        return service.fares(access.requireAdmin(req),rules);
    }
    @GetMapping("/fare-rules/estimate")
    public Object estimate(HttpServletRequest req,@RequestParam long meters) {
        access.requireAdmin(req);
        return row("price",service.estimate(meters));
    }
}
