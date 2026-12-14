package com.metro.mapper;

import java.util.*;
import org.apache.ibatis.annotations.Mapper;

@Mapper
public interface AccountMapper {
    Map<String,Object> login(String username);
    Map<String,Object> profile(long id);
    int create(String username, String hash, String role);
    int history(Map<String,Object> summary);
    List<Map<String,Object>> recent(long uid, int offset);
    List<Map<String,Object>> favorites(long uid);
    int saveFavorite(long uid,long start,long end,String strategy);
    int removeFavorite(long uid,long id);
}
