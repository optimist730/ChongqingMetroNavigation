package com.metro.mapper;

import java.math.BigDecimal;
import java.util.*;
import org.apache.ibatis.annotations.Mapper;

@Mapper
public interface NetworkMapper {
    long version();
    List<Long> interrupted();
    long lockVersion();
    List<Map<String,Object>> stations();
    List<Map<String,Object>> lines();
    List<Map<String,Object>> memberships();
    List<Map<String,Object>> segments();
    List<Map<String,Object>> transfers();
    List<Map<String,Object>> edges();
    boolean activeStation(long id);
    BigDecimal fare(long meters);
}
