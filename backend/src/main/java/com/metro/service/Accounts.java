package com.metro.service;

import java.util.*;
import com.metro.mapper.*;
import com.metro.algorithm.RouteGraph.Mode;
import org.springframework.security.crypto.bcrypt.BCryptPasswordEncoder;
import org.springframework.stereotype.Service;
import static com.metro.common.Fields.*;

@Service
public class Accounts {
    private final AccountMapper db;
    private final NetworkMapper network;
    private final BCryptPasswordEncoder encoder = new BCryptPasswordEncoder();
    public Accounts(AccountMapper db, NetworkMapper network) { this.db=db; this.network=network; }

    public Map<String,Object> profile(Long id) { return id==null ? null : db.profile(id); }

    public long authenticate(Map<String,Object> body, boolean register) {
        String name = text(body,"username",64);
        require(body.get("password") instanceof String, "请输入密码");
        String password=(String)body.get("password");
        require(password.length()>=8 && password.getBytes(java.nio.charset.StandardCharsets.UTF_8).length<=72,
            "密码至少 8 个字符，最多 72 个 UTF-8 字节");
        if (register) {
            require(!"admin".equalsIgnoreCase(name) && name.matches("[\\p{L}\\p{N}_.-]{2,32}"),"账号需为 2–32 位字母、汉字、数字或 _.-");
            db.create(name,encoder.encode(password),"USER");
        }
        var user=db.login(name);
        require(user!=null && encoder.matches(password,(String)user.get("password_hash")), "账号或密码错误，或账号已停用");
        return number(user,"id");
    }

    public void remember(long uid, long start, long end, Map<String,Object> route) {
        var totals=(com.metro.algorithm.RouteGraph.Cost)route.get("totals");
        db.history(row("uid",uid,"start",start,"end",end,"strategy",Mode.parse((String)route.get("mode")).name(),
            "algorithm",route.get("algorithm").toString().toUpperCase(Locale.ROOT),
            "status",totals==null?"UNREACHABLE":"SUCCESS","distance",totals==null?null:totals.distance_m(),
            "duration",totals==null?null:totals.time_s(),"changes",totals==null?null:totals.transfers(),
            "fare",route.get("fare_yuan"),"version",route.get("graph_version")));
    }
    public List<Map<String,Object>> history(long uid,int page) {
        require(page>=0 && page<1000000,"页码不正确");
        return db.recent(uid,page*20);
    }
    public List<Map<String,Object>> favorites(long uid) { return db.favorites(uid); }
    public void favorite(long uid,Map<String,Object> body) {
        long start=positive(body,"start"),end=positive(body,"end");
        require(start!=end && network.activeStation(start) && network.activeStation(end),"请选择两个不同且启用的车站");
        db.saveFavorite(uid,start,end,Mode.parse(text(body,"mode",16)).name());
    }
    public void remove(long uid,long id) {
        require(db.removeFavorite(uid,id)==1,"收藏不存在");
    }
}
