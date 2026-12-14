package com.metro.controller;

import com.metro.config.Access;
import com.metro.service.Accounts;
import jakarta.servlet.http.*;
import java.util.*;
import org.springframework.web.bind.annotation.*;
import static com.metro.common.Fields.*;
import static com.metro.config.Access.requireUser;

@RestController
@RequestMapping("/api")
public class AccountController {
    private final Accounts accounts;
    public AccountController(Accounts accounts) { this.accounts=accounts; }
    @GetMapping("/auth/session")
    public Object session(HttpSession session) {
        return row("user",accounts.profile((Long)session.getAttribute("uid")),"csrf",Access.token(session));
    }
    @PostMapping("/auth/{action:register|login}")
    public Object authenticate(@PathVariable String action,@RequestBody Map<String,Object> body,HttpServletRequest request) {
        long id=accounts.authenticate(body,action.equals("register"));
        request.changeSessionId();
        var session=request.getSession();
        session.setAttribute("uid",id);
        session.removeAttribute("csrf");
        return session(session);
    }
    @PostMapping("/auth/logout")
    public Object logout(HttpServletRequest req) {
        req.getSession().invalidate();
        return session(req.getSession(true));
    }
    @GetMapping("/history")
    public Object history(HttpServletRequest req,@RequestParam(defaultValue="0") int page) {
        return accounts.history(requireUser(req),page);
    }
    @GetMapping("/favorites")
    public Object favorites(HttpServletRequest req) { return accounts.favorites(requireUser(req)); }
    @PostMapping("/favorites")
    public Object add(HttpServletRequest req,@RequestBody Map<String,Object> body) {
        accounts.favorite(requireUser(req),body);
        return favorites(req);
    }
    @DeleteMapping("/favorites/{id}")
    public Object remove(HttpServletRequest req,@PathVariable long id) {
        accounts.remove(requireUser(req),id);
        return favorites(req);
    }
}
