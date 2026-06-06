package com.sixg.bscontrol.controller;

import com.sixg.bscontrol.model.BaseStation;
import com.sixg.bscontrol.service.BaseStationService;
import org.springframework.stereotype.Controller;
import org.springframework.ui.Model;
import org.springframework.web.bind.annotation.*;

import java.util.List;

/**
 * 页面路由控制器
 */
@Controller
public class PageController {

    private final BaseStationService baseStationService;

    public PageController(BaseStationService baseStationService) {
        this.baseStationService = baseStationService;
    }

    @GetMapping("/")
    public String index() {
        return "redirect:/dashboard";
    }

    @GetMapping("/dashboard")
    public String dashboard(Model model) {
        List<BaseStation> stations = baseStationService.findAll();
        model.addAttribute("stations", stations);
        model.addAttribute("activePage", "dashboard");
        return "dashboard";
    }

    @GetMapping("/monitor")
    public String monitor(Model model) {
        List<BaseStation> stations = baseStationService.findAll();
        model.addAttribute("stations", stations);
        model.addAttribute("activePage", "monitor");
        return "monitor";
    }

    @GetMapping("/config")
    public String config(Model model) {
        model.addAttribute("activePage", "config");
        return "config";
    }

    @GetMapping("/alarms")
    public String alarms(Model model) {
        model.addAttribute("activePage", "alarms");
        return "alarms";
    }

    @GetMapping("/logs")
    public String logs(Model model) {
        model.addAttribute("activePage", "logs");
        return "logs";
    }

    @GetMapping("/login")
    public String login() {
        return "login";
    }
}
