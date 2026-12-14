package com.metro.service;

import com.metro.algorithm.RouteGraph;
import com.metro.algorithm.RouteGraph.*;
import com.metro.mapper.NetworkMapper;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.*;
import java.util.*;
import static com.metro.common.Fields.*;

@Service
@Transactional(readOnly=true, isolation=Isolation.REPEATABLE_READ)
public class Navigation {
    private final NetworkMapper db;
    public Navigation(NetworkMapper db) { this.db=db; }

    public List<Map<String,Object>> items(String kind) {
        var items = switch (kind) {
            case "lines" -> db.lines();
            case "stations" -> db.stations();
            case "line-stations" -> db.memberships();
            case "segments" -> db.segments();
            case "transfers" -> db.transfers();
            default -> throw new IllegalArgumentException("未知路网类型");
        };
        for (var item : items) {
            for (String key:List.of("enabled","is_loop","available","interrupted")) {
                if (item.containsKey(key)) item.put(key,flag(item,key));
            }
        }
        return items;
    }

    public Map<String,Object> status() {
        return row("graph_version",db.version(),"interrupted",db.interrupted());
    }

    public Map<String,Object> network() {
        long version=db.version();
        var members=items("line-stations");
        var stations=items("stations");
        for (var station:stations) {
            station.put("station_codes",members.stream().filter(m->number(m,"station_id")==number(station,"id"))
                .map(m->m.get("station_code")).distinct().toList());
        }
        return row("graph_version",version,"stations",stations,"lines",items("lines"),
            "line_stations",members,"ride_edges",items("segments"),"transfer_edges",items("transfers"));
    }

    public List<Map<String,Object>> line(long id) {
        var stations=items("stations");
        var result=items("line-stations").stream().filter(m->number(m,"line_id")==id).toList();
        for (var m:result) m.put("station",stations.stream().filter(s->number(s,"id")==number(m,"station_id")).findFirst().orElseThrow());
        return result;
    }

    public Object search(String keyword) {
        String query=keyword.trim().toLowerCase(Locale.ROOT);
        Set<Long> matches=new HashSet<>();
        if (!query.isEmpty()) for (var m:db.memberships()) {
            if (m.get("station_code").toString().toLowerCase(Locale.ROOT).contains(query))
                matches.add(number(m,"station_id"));
        }
        return items("stations").stream().filter(s->s.get("name").toString().toLowerCase(Locale.ROOT).contains(query)
            || s.get("station_code").toString().toLowerCase(Locale.ROOT).contains(query)
            || matches.contains(number(s,"id"))).toList();
    }
    public Object detail(long id) {
        var station=items("stations").stream().filter(s->number(s,"id")==id).findFirst()
            .orElseThrow(()->new IllegalArgumentException("车站不存在"));
        var facilities=(String)station.get("facilities");
        station.put("facilities",facilities==null || facilities.isBlank()?List.of():facilities.split("、"));
        var members=items("line-stations");
        station.put("line_ids",members.stream().filter(m->number(m,"station_id")==id).map(m->m.get("line_id")).toList());
        station.put("neighbors",snapshot(members).edges.stream().filter(e->e.from().station_id()==id).toList());
        return station;
    }

    private record Snapshot(List<Vertex> vertices,List<Edge> edges) {}
    private Snapshot snapshot(List<Map<String,Object>> members) {
        Map<Long,Vertex> vertices=new LinkedHashMap<>();
        for (var m:members) if (flag(m,"available")) {
            long id=number(m,"id");
            vertices.put(id,new Vertex(id,number(m,"station_id"),number(m,"line_id")));
        }
        var edges=new ArrayList<Edge>();
        for (var e:db.edges()) {
            String type=(String)e.get("edge_type");
            // Independent AUTO_INCREMENT sequences can overlap. Reserve negative wire IDs for transfers.
            long key=number(e,"edge_id")*(type.equals("ride")?1:-1);
            edges.add(new Edge(key,type,vertices.get(number(e,"from_line_station_id")),
                vertices.get(number(e,"to_line_station_id")),
                new Cost(number(e,"distance_m"),number(e,"time_sec"),number(e,"transfer_count"))));
        }
        return new Snapshot(List.copyOf(vertices.values()),edges);
    }

    public List<Map<String,Object>> plan(long start,long end,Mode requested,String algorithm,boolean compare) {
        require(Set.of("dijkstra","floyd").contains(algorithm),"不支持的算法");
        long version=db.version();
        require(db.activeStation(start) && db.activeStation(end),"车站不存在或已停用，请刷新路网");
        var snap=snapshot(items("line-stations"));
        var graph=new RouteGraph(snap.vertices,snap.edges);
        var shortest=graph.solve(start,end,Mode.DISTANCE,false);
        var fare=shortest==null ? null : db.fare(shortest.totals().distance_m());
        require(shortest==null || fare!=null,"缺少适用票价档位");
        var routes=new ArrayList<Map<String,Object>>();
        for (Mode mode:compare?Mode.values():new Mode[]{requested}) {
            Path path=mode==Mode.DISTANCE && algorithm.equals("dijkstra") ? shortest :
                graph.solve(start,end,mode,algorithm.equals("floyd"));
            List<Edge> edges=path==null?List.of():path.edges();
            var sequence=new ArrayList<Long>();
            sequence.add(start);
            for (var edge:edges) if (edge.type().equals("ride")) sequence.add(edge.to().station_id());
            routes.add(row("mode",mode.key(),"algorithm",algorithm,"graph_version",version,
                "reachable",path!=null,"message",path==null?"当前没有可达路线，请检查停运信息":start==end?"起点与终点相同，无需移动":"",
                "totals",path==null?null:path.totals(),"fare_yuan",fare,
                "fare_distance_m",shortest==null?null:shortest.totals().distance_m(),
                "station_sequence",sequence,"edges",edges,"segments",segments(edges)));
        }
        return routes;
    }

    private static List<Map<String,Object>> segments(List<Edge> edges) {
        var result=new ArrayList<Map<String,Object>>();
        for (int i=0;i<edges.size();) {
            var e=edges.get(i++);
            if (e.type().equals("transfer")) {
                result.add(row("type","transfer","station_id",e.from().station_id(),
                    "from_line_id",e.from().line_id(),"to_line_id",e.to().line_id(),"edge_ids",List.of(e.id())));
                continue;
            }
            var ids=new ArrayList<>(List.of(e.id()));
            var stops=new ArrayList<>(List.of(e.from().station_id(),e.to().station_id()));
            while (i<edges.size() && edges.get(i).type().equals("ride")) {
                var next=edges.get(i++);
                stops.add(next.to().station_id());
                ids.add(next.id());
            }
            result.add(row("type","ride","line_id",e.from().line_id(),"station_ids",stops,"edge_ids",ids));
        }
        return result;
    }
}
