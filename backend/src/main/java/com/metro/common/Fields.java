package com.metro.common;

import java.util.LinkedHashMap;
import java.util.Map;

public final class Fields {
    private Fields() {}

    public static Map<String,Object> row(Object... entries) {
        var result = new LinkedHashMap<String,Object>();
        for (int i = 0; i < entries.length; i += 2) result.put((String) entries[i], entries[i+1]);
        return result;
    }

    public static void require(boolean condition, String message) {
        if (!condition) throw new IllegalArgumentException(message);
    }

    public static long number(Map<String,?> data, String key) {
        try { return Long.parseLong(String.valueOf(data.get(key))); }
        catch (NumberFormatException ex) { throw new IllegalArgumentException("请填写有效整数 · " + key); }
    }

    public static long positive(Map<String,?> data, String key) {
        long value = number(data, key);
        require(value > 0 && value <= 9007199254740991L, "编号或数值超出范围 · " + key);
        return value;
    }

    public static String text(Map<String,?> data, String key, int max) {
        var value = data.get(key);
        require(value instanceof String s && !s.isBlank() && s.trim().length() <= max, "必填内容为空或过长 · " + key);
        return value.toString().trim();
    }

    public static boolean flag(Map<String,?> data, String key) {
        return Boolean.TRUE.equals(data.get(key)) || "1".equals(String.valueOf(data.get(key)));
    }
}
