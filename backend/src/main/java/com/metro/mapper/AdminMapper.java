package com.metro.mapper;

import org.apache.ibatis.annotations.Mapper;
import java.util.*;
import java.math.BigDecimal;

@Mapper
public interface AdminMapper {
    int create(Map<String,Object> record);
    int update(Map<String,Object> record);
    int disable(String kind,long id);
    int enableUser(long id,boolean enabled);
    List<Map<String,Object>> users();
    List<Map<String,Object>> interruptions();
    List<Map<String,Object>> fares();
    List<Map<String,Object>> logs(int offset);
    List<Map<String,Object>> trend();
    List<Map<String,Object>> popular();
    Map<String,Object> statistics();
    void insertBetween(Map<String,Object> input);
    void interrupt(long id,long start,long end,String reason,long actor);
    int cancel(long id);
    BigDecimal lockBase();
    int clearTiers();
    int setFare(int meters,BigDecimal price);
    int log(long actor,String action,String target,String key,String detail);
}
