package com.metro.algorithm;

import java.util.*;

public final class RouteGraph {
    public enum Mode { DISTANCE, TIME, TRANSFER;
        public static Mode parse(String key) {
            return switch (key) {
                case "distance" -> DISTANCE;
                case "time" -> TIME;
                case "transfers" -> TRANSFER;
                default -> throw new IllegalArgumentException("未知规划策略");
            };
        }
        public String key() { return this == TRANSFER ? "transfers" : name().toLowerCase(Locale.ROOT); }
    }
    public record Vertex(long id, long station_id, long line_id) {}
    public record Cost(long distance_m, long time_s, long transfers) {
        static final Cost ZERO = new Cost(0,0,0);
        Cost plus(Cost b) {
            return new Cost(Math.addExact(distance_m,b.distance_m), Math.addExact(time_s,b.time_s),
                Math.addExact(transfers,b.transfers));
        }
        int compare(Cost b, Mode mode) {
            int distance = Long.compare(distance_m,b.distance_m);
            int time = Long.compare(time_s,b.time_s);
            int changes = Long.compare(transfers,b.transfers);
            return switch (mode) {
                case DISTANCE -> distance != 0 ? distance : changes != 0 ? changes : time;
                case TIME -> time != 0 ? time : changes != 0 ? changes : distance;
                case TRANSFER -> changes != 0 ? changes : time != 0 ? time : distance;
            };
        }
    }
    public record Edge(long id, String type, Vertex from, Vertex to, Cost weights) {}
    public record Path(Cost totals, List<Edge> edges) {}
    private record State(int index, Cost cost) {}
    private final Map<Long,Integer> index = new HashMap<>();
    private final Map<Long,List<Integer>> stops = new HashMap<>();
    private final List<List<Edge>> outgoing = new ArrayList<>();

    public RouteGraph(List<Vertex> vertices, List<Edge> edges) {
        for (Vertex vertex : vertices) {
            int i = outgoing.size();
            index.put(vertex.id,i);
            stops.computeIfAbsent(vertex.station_id, ignored -> new ArrayList<>()).add(i);
            outgoing.add(new ArrayList<>());
        }
        for (Edge e : edges) outgoing.get(index.get(e.from.id)).add(e);
    }

    public Path solve(long start, long end, Mode mode, boolean floyd) {
        if (start == end) return new Path(Cost.ZERO,List.of());
        if (!stops.containsKey(start) || !stops.containsKey(end)) return null;
        return floyd ? floyd(start,end,mode) : dijkstra(start,end,mode);
    }

    private Path dijkstra(long start, long end, Mode mode) {
        Cost[] best = new Cost[outgoing.size()];
        Edge[] via = new Edge[outgoing.size()];
        var queue = new PriorityQueue<State>(Comparator.<State,Cost>comparing(State::cost,
            (a,b) -> a.compare(b,mode)).thenComparingInt(State::index));
        for (int i : stops.get(start)) {
            best[i] = Cost.ZERO;
            queue.add(new State(i,Cost.ZERO));
        }
        while (!queue.isEmpty()) {
            State state = queue.remove();
            int i = state.index;
            if (state.cost != best[i]) continue;
            if (stops.get(end).contains(i)) {
                var edges = new LinkedList<Edge>();
                for (Edge e=via[i]; e!=null; e=via[index.get(e.from.id)]) edges.addFirst(e);
                return new Path(best[i],edges);
            }
            for (Edge e : outgoing.get(i)) {
                int j = index.get(e.to.id);
                Cost next = state.cost.plus(e.weights);
                if (best[j] == null || next.compare(best[j],mode)<0) {
                    best[j]=next;
                    via[j]=e;
                    queue.add(new State(j,next));
                }
            }
        }
        return null;
    }

    private Path floyd(long start, long end, Mode mode) {
        int n=outgoing.size();
        if (n>750) throw new IllegalArgumentException("当前线网过大，请改用 Dijkstra");
        Cost[][] best = new Cost[n][n];
        Edge[][] first = new Edge[n][n];
        for (int i=0; i<n; i++) {
            best[i][i]=Cost.ZERO;
            for (Edge e:outgoing.get(i)) {
                int j=index.get(e.to.id);
                if (best[i][j]==null || e.weights.compare(best[i][j],mode)<0) {
                    best[i][j]=e.weights;
                    first[i][j]=e;
                }
            }
        }
        for (int k=0; k<n; k++) for (int i=0; i<n; i++) {
            if (best[i][k]==null || i==k) continue;
            for (int j=0; j<n; j++) {
                if (best[k][j]==null || j==k) continue;
                var candidate=best[i][k].plus(best[k][j]);
                if (best[i][j]==null || candidate.compare(best[i][j],mode)<0) {
                    best[i][j]=candidate;
                    first[i][j]=first[i][k];
                }
            }
        }
        int a=-1,b=-1;
        for (int i:stops.get(start)) for (int j:stops.get(end)) {
            if (best[i][j]!=null && (a<0 || best[i][j].compare(best[a][b],mode)<0)) { a=i; b=j; }
        }
        if (a<0) return null;
        var edges = new ArrayList<Edge>();
        for (int v=a; v!=b; v=index.get(first[v][b].to.id)) edges.add(first[v][b]);
        return new Path(best[a][b],edges);
    }
}
