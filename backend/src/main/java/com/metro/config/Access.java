package com.metro.config;

import java.util.*;
import com.metro.service.Accounts;
import jakarta.servlet.http.*;
import org.springframework.context.annotation.Configuration;
import org.springframework.web.servlet.HandlerInterceptor;
import org.springframework.web.servlet.config.annotation.*;
import org.springframework.http.HttpStatus;
import org.springframework.web.server.ResponseStatusException;
import static com.metro.common.Fields.*;

@Configuration
public class Access implements WebMvcConfigurer, HandlerInterceptor {
    private final Accounts accounts;
    public Access(Accounts accounts) { this.accounts=accounts; }
    @Override public void addInterceptors(InterceptorRegistry registry) {
        registry.addInterceptor(this).addPathPatterns("/api/**");
    }

    public static String token(HttpSession session) {
        synchronized(session) {
            if (session.getAttribute("csrf")==null) session.setAttribute("csrf",UUID.randomUUID().toString());
            return (String)session.getAttribute("csrf");
        }
    }
    public static Long uid(HttpServletRequest request) { return (Long)request.getAttribute("uid"); }
    @Override public boolean preHandle(HttpServletRequest req,HttpServletResponse res,Object handler) {
        res.setHeader("Cache-Control","no-store");
        HttpSession session=req.getSession(false);
        if (!Set.of("GET","HEAD","OPTIONS").contains(req.getMethod())
                && (session==null || !token(session).equals(req.getHeader("X-CSRF-Token")))) {
            throw new ResponseStatusException(HttpStatus.FORBIDDEN,"会话已变化，请刷新页面");
        }
        var user = accounts.profile(session==null ? null : (Long)session.getAttribute("uid"));
        if (user!=null) req.setAttribute("uid",number(user,"id"));
        return true;
    }
    public static long requireUser(HttpServletRequest req) {
        if (uid(req)==null) throw new ResponseStatusException(HttpStatus.UNAUTHORIZED,"请先登录");
        return uid(req);
    }
    public long requireAdmin(HttpServletRequest req) {
        long id=requireUser(req);
        var user=accounts.profile(id);
        if (user==null || !"ADMIN".equals(user.get("role")))
            throw new ResponseStatusException(HttpStatus.FORBIDDEN,"仅管理员可执行此操作");
        return id;
    }
}
