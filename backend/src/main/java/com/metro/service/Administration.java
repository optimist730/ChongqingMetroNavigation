package com.metro.service;

import com.metro.mapper.*;
import java.math.BigDecimal;
import java.util.*;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;
import static com.metro.common.Fields.*;

@Service
public class Administration {
    private final AdminMapper db;
    private final NetworkMapper net;
    private final Navigation navigation;
    private final AccountMapper accounts;
    public Administration(AdminMapper db,NetworkMapper net,Navigation navigation,AccountMapper accounts) {
        this.accounts=accounts;
        this.db=db; this.net=net; this.navigation=navigation;
    }
    public Object list(String kind,int page) {
        require(page>=0 && page<=1000000,"无效页码");
        return switch(kind) {
            case "users" -> db.users();
            case "logs" -> db.logs(page*20);
            case "fare-rules" -> db.fares();
            case "interruptions" -> db.interruptions();
            case "statistics" -> row("counts",db.statistics(),"trend",db.trend(),"popular",db.popular());
            default -> navigation.items(kind);
        };
    }
    public BigDecimal estimate(long meters) {
        require(meters>=0 && meters<=Integer.MAX_VALUE,"里程超出范围");
        return net.fare(meters);
    }

    private static Map<String,Object> find(List<Map<String,Object>> items,long id) {
        return items.stream().filter(x->number(x,"id")==id).findFirst()
            .orElseThrow(()->new IllegalArgumentException("未找到对应记录"));
    }
    private static long value(Map<String,Object> p,String key) {
        long n=positive(p,key);
        require(n<=Integer.MAX_VALUE,"数值过大");
        return n;
    }
    private static String code(String prefix) {
        return prefix+UUID.randomUUID().toString().replace("-","").substring(0,12).toUpperCase(Locale.ROOT);
    }
    private static void station(Map<String,Object> p) {
        p.put("name",text(p,"name",100));
        p.put("code",code("S"));
        for (var field:List.of("map_x","map_y","longitude","latitude")) {
            Object v=p.get(field);
            if (v==null || v.equals("")) p.put(field,null);
            else {
                try { p.put(field,new BigDecimal(v.toString())); }
                catch(NumberFormatException ex){throw new IllegalArgumentException("请输入正确的坐标");}
            }
        }
        require((p.get("map_x")==null)==(p.get("map_y")==null),"示意图坐标必须成对填写");
    }
    private void endpoints(Map<String,Object> p,boolean ride) {
        var members=net.memberships();
        var a=find(members,positive(p,"a"));
        var b=find(members,positive(p,"b"));
        long line=number(a,"line_id");
        if (ride) {
            long diff=Math.abs(number(a,"station_order")-number(b,"station_order"));
            boolean loop=flag(find(net.lines(),line),"is_loop");
            long size=members.stream().filter(m->number(m,"line_id")==line).count();
            require(line==number(b,"line_id") && diff>0 && (diff==1 || loop && diff==size-1),
                "运行区间必须连接同线相邻站，环线允许首尾连接");
            value(p,"distance_m");
        } else {
            require(line!=number(b,"line_id") && number(a,"station_id")==number(b,"station_id"),"换乘需在同站不同线路之间进行");
        }
        value(p,"time_s");
        p.put("source","后台维护");
    }
    private void verifyAdmin(long actor) {
        var profile=accounts.profile(actor);
        require(profile!=null && "ADMIN".equals(profile.get("role")),"仅管理员可修改数据");
    }
    private void lock(Map<String,Object> p) {
        long version=net.lockVersion();
        require(!p.containsKey("graph_version") || version==number(p,"graph_version"),"路网已变化，请刷新后重试");
    }
    private Object audit(long actor,String action,String kind,Object id,String summary) {
        db.log(actor,action,kind.replace('-','_'),String.valueOf(id),summary);
        return row("graph_version",net.version(),"id",id);
    }

    @Transactional(rollbackFor=Exception.class)
    public Object save(long actor,String kind,Long id,Map<String,Object> data,boolean disable) {
        lock(data);
        verifyAdmin(actor);
        var p=new LinkedHashMap<>(data);
        p.remove("id");
        require(Set.of("stations","lines","line-stations","segments","transfers").contains(kind),"未知资源");
        if (disable) {
            require(id!=null && db.disable(kind,id)==1,"记录不存在");
            return audit(actor,"停用",kind,id,"已停止参与导航计算");
        }
        if (id!=null) {
            var current=find(navigation.items(kind),id);
            current.forEach(p::putIfAbsent);
            p.put("id",id);
            if (kind.equals("segments")) {
                p.put("a",current.get("from_line_station_id"));
                p.put("b",current.get("to_line_station_id"));
            }
        }
        p.put("kind",kind);
        require(p.getOrDefault("enabled",true) instanceof Boolean,"无效状态");
        p.put("enabled",p.getOrDefault("enabled",true));
        switch (kind) {
            case "stations" -> station(p);
            case "lines" -> {
                p.put("name",text(p,"name",64));
                require(text(p,"color",7).matches("#[0-9a-fA-F]{6}"),"线路颜色格式错误");
                if (id==null) {
                    p.put("code",text(p,"line_code",32));
                    p.put("is_loop",flag(p,"is_loop"));
                }
            }
            case "line-stations" -> {
                if (id==null) {
                    long line=positive(p,"line_id");
                    var members=net.memberships().stream().filter(m->number(m,"line_id")==line).toList();
                    require(net.activeStation(positive(p,"station_id")) && flag(find(net.lines(),line),"enabled"),"请选择启用的线路与站点");
                    if (flag(find(net.lines(),line),"is_loop") && members.size()>2) {
                        long a=number(members.getFirst(),"id"), b=number(members.getLast(),"id");
                        require(net.segments().stream().noneMatch(e->flag(e,"enabled") &&
                            Set.of(a,b).contains(number(e,"from_line_station_id")) && Set.of(a,b).contains(number(e,"to_line_station_id"))),
                            "环线已闭合，不能追加站点");
                    }
                    p.put("station_order",members.size()+1);
                    p.put("code",code("LS"));
                }
            }
            case "segments" -> endpoints(p,true);
            case "transfers" -> {
                if (id==null) endpoints(p,false);
                else { value(p,"time_s"); p.put("source","后台维护"); }
            }
        }
        if (id==null) db.create(p); else db.update(p);
        String summary=switch(kind) {
            case "segments" -> p.get("distance_m")+" 米 · "+p.get("time_s")+" 秒";
            case "transfers" -> "换乘时间 "+p.get("time_s")+" 秒";
            case "line-stations" -> "线路 "+p.get("line_id")+" · 站点 "+p.get("station_id");
            default -> String.valueOf(p.get("name"));
        };
        summary+=" · "+(flag(p,"enabled")?"启用":"停用");
        return audit(actor,id==null?"新增":"修改",kind,p.get("id"),summary);
    }

    @Transactional(rollbackFor=Exception.class)
    public Object insert(long actor,Map<String,Object> data) {
        lock(data);
        verifyAdmin(actor);
        var p=new LinkedHashMap<>(data);
        long line=positive(p,"line_id");
        positive(p,"a"); positive(p,"b");
        for (String key:List.of("ac","ca","cb","bc")) {
            value(p,key); value(p,key+"_sec");
        }
        if (p.get("station_id")==null) {
            var s=row("kind","stations","name",p.get("name"),"enabled",true,"map_x",p.get("map_x"),"map_y",p.get("map_y"));
            station(s);
            db.create(s);
            p.put("station_id",s.get("id"));
        }
        long sid=positive(p,"station_id");
        p.put("code",code("LS"));
        db.insertBetween(p);
        return audit(actor,"事务插站","line_stations",sid,"线路 "+line+" · 原站点关联 "+p.get("a")+" → "+p.get("b")+"，替换为四条有向区间");
    }

    @Transactional(rollbackFor=Exception.class)
    public Object interrupt(long actor,Map<String,Object> p) {
        lock(p);
        verifyAdmin(actor);
        long id=positive(p,"segment_id"),start=positive(p,"start"),end=positive(p,"end");
        String reason=text(p,"reason",255);
        require(end>start && end<=253402300799L,"结束时间必须晚于开始时间");
        db.interrupt(id,start,end,reason,actor);
        boolean both=flag(p,"both");
        if (both) {
            var edges=net.segments();
            var e=find(edges,id);
            var reverse=edges.stream().filter(r->number(r,"from_line_station_id")==number(e,"to_line_station_id")
                && number(r,"to_line_station_id")==number(e,"from_line_station_id")).findFirst()
                .orElseThrow(()->new IllegalArgumentException("缺少反向区间，已回滚"));
            db.interrupt(number(reverse,"id"),start,end,reason,actor);
        }
        return audit(actor,both?"双向停运":"单向停运","service_interruptions",id,reason);
    }

    @Transactional(rollbackFor=Exception.class)
    public Object cancel(long actor,long id) {
        net.lockVersion();
        verifyAdmin(actor);
        require(db.cancel(id)==1,"停运记录已结束、已撤销或不存在");
        return audit(actor,"撤销停运","service_interruptions",id,"撤销该方向的停运安排");
    }

    @Transactional(rollbackFor=Exception.class)
    public Object fares(long actor,List<Map<String,Object>> rules) {
        net.lockVersion();
        verifyAdmin(actor);
        require(db.lockBase()!=null && !rules.isEmpty() && rules.size()<=200,"请保留 0 米基础档位");
        int previous=-1;
        BigDecimal last=BigDecimal.ZERO;
        db.clearTiers();
        for (var rule:rules) {
            long meters=number(rule,"meters");
            BigDecimal price;
            try { price=new BigDecimal(String.valueOf(rule.get("price"))); }
            catch(NumberFormatException ex){throw new IllegalArgumentException("票价格式错误");}
            require((previous>=0 || meters==0) && meters>previous && meters<=Integer.MAX_VALUE &&
                price.scale()<=2 && price.compareTo(last)>=0 && price.compareTo(BigDecimal.valueOf(1000000))<0,
                "首档必须为 0 米，距离严格递增，票价非递减且最多两位小数");
            previous=(int)meters; last=price;
            db.setFare(previous,price);
        }
        return audit(actor,"票价调整","fare_rules","all","已更新 "+rules.size()+" 个档位");
    }

    @Transactional(rollbackFor=Exception.class)
    public Object user(long actor,long id,boolean enabled) {
        verifyAdmin(actor);
        require(db.enableUser(id,enabled)==1,"仅允许调整普通用户状态");
        return audit(actor,enabled?"启用":"停用","users",id,"普通用户状态调整");
    }
}
