package com.metro.controller;

import com.metro.algorithm.RouteGraph.Mode;
import com.metro.service.*;
import com.metro.config.Access;
import jakarta.servlet.http.HttpServletRequest;
import org.springframework.web.bind.annotation.*;
import org.springframework.dao.DataAccessException;
import java.util.*;
import static com.metro.common.Fields.*;

@RestController
@RequestMapping("/api")
public class NavigationController {
    private final Navigation navigation;
    private final Accounts accounts;
    public NavigationController(Navigation navigation,Accounts accounts) {
        this.navigation=navigation; this.accounts=accounts;
    }
    @GetMapping("/network/status") public Object status() {return navigation.status();}
    @GetMapping("/network") public Object network() {return navigation.network();}
    @GetMapping("/lines") public Object lines() {return navigation.items("lines");}
    @GetMapping("/lines/{id}/stations") public Object line(@PathVariable long id) {return navigation.line(id);}
    @GetMapping("/stations") public Object stations(@RequestParam(defaultValue="") String keyword) {return navigation.search(keyword);}
    @GetMapping("/stations/{id}") public Object station(@PathVariable long id) {return navigation.detail(id);}
    @PostMapping("/routes/plan")
    public Object plan(@RequestBody Map<String,Object> params,HttpServletRequest request) {
        long start=positive(params,"start_station_id"), end=positive(params,"end_station_id");
        var mode=Mode.parse(text(params,"mode",16));
        boolean compare=flag(params,"compare");
        var routes=navigation.plan(start,end,mode,text(params,"algorithm",16),compare);
        var selected=routes.stream().filter(r->mode.key().equals(r.get("mode"))).findFirst().orElseThrow();
        Long uid=Access.uid(request);
        if (uid!=null) {
            try { accounts.remember(uid,start,end,selected); }
            catch (DataAccessException failure) { selected.put("warning","本次查询未能写入历史记录"); }
        }
        return compare?row("routes",routes):selected;
    }
}
