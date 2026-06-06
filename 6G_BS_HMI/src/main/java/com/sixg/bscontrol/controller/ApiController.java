package com.sixg.bscontrol.controller;

import com.sixg.bscontrol.model.AlarmRecord;
import com.sixg.bscontrol.model.BaseStation;
import com.sixg.bscontrol.model.ConfigTemplate;
import com.sixg.bscontrol.model.OperationLog;
import com.sixg.bscontrol.service.AlarmService;
import com.sixg.bscontrol.service.BaseStationService;
import com.sixg.bscontrol.service.ConfigTemplateService;
import com.sixg.bscontrol.service.OperationLogService;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.*;

import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * REST API 控制器
 */
@RestController
@RequestMapping("/api")
public class ApiController {

    private final BaseStationService baseStationService;
    private final AlarmService alarmService;
    private final OperationLogService operationLogService;
    private final ConfigTemplateService configTemplateService;

    public ApiController(BaseStationService baseStationService,
                         AlarmService alarmService,
                         OperationLogService operationLogService,
                         ConfigTemplateService configTemplateService) {
        this.baseStationService = baseStationService;
        this.alarmService = alarmService;
        this.operationLogService = operationLogService;
        this.configTemplateService = configTemplateService;
    }

    // ==================== 基站 ====================

    @GetMapping("/stations")
    public List<BaseStation> getStations() {
        return baseStationService.findAll();
    }

    @GetMapping("/stations/{id}")
    public ResponseEntity<BaseStation> getStation(@PathVariable Long id) {
        return baseStationService.findById(id)
                .map(ResponseEntity::ok)
                .orElse(ResponseEntity.notFound().build());
    }

    @PostMapping("/stations/{id}/refresh")
    public ResponseEntity<BaseStation> refreshStation(@PathVariable Long id) {
        BaseStation bs = baseStationService.simulateData(id);
        if (bs == null) return ResponseEntity.notFound().build();
        operationLogService.log("系统", "刷新数据", "基站-" + bs.getName(), "实时数据刷新", "SUCCESS");
        return ResponseEntity.ok(bs);
    }

    @PostMapping("/stations/{id}/command")
    public ResponseEntity<Map<String, String>> sendCommand(
            @PathVariable Long id,
            @RequestBody Map<String, String> body) {
        String command = body.get("command");
        String detail = "执行指令: " + command;
        operationLogService.log("admin", "基站控制", "基站ID-" + id, detail, "SUCCESS");

        Map<String, String> result = new HashMap<>();
        result.put("status", "success");
        result.put("message", "指令 " + command + " 已下发");
        return ResponseEntity.ok(result);
    }

    // ==================== 告警 ====================

    @GetMapping("/alarms")
    public List<AlarmRecord> getAlarms() {
        return alarmService.findAll();
    }

    @GetMapping("/alarms/unacknowledged")
    public Map<String, Object> getUnacknowledgedAlarms() {
        Map<String, Object> result = new HashMap<>();
        result.put("count", alarmService.getUnacknowledgedCount());
        result.put("alarms", alarmService.getUnacknowledged());
        return result;
    }

    @PostMapping("/alarms/{id}/acknowledge")
    public ResponseEntity<AlarmRecord> acknowledgeAlarm(@PathVariable Long id,
                                                         @RequestBody Map<String, String> body) {
        String user = body.getOrDefault("user", "admin");
        AlarmRecord alarm = alarmService.acknowledge(id, user);
        if (alarm == null) return ResponseEntity.notFound().build();
        operationLogService.log(user, "确认告警", "告警ID-" + id, alarm.getMessage(), "SUCCESS");
        return ResponseEntity.ok(alarm);
    }

    @PostMapping("/alarms/generate")
    public ResponseEntity<AlarmRecord> generateAlarm(@RequestBody Map<String, String> body) {
        Long stationId = Long.parseLong(body.getOrDefault("stationId", "1"));
        AlarmRecord alarm = alarmService.generateRandomAlarm(stationId);
        return ResponseEntity.ok(alarm);
    }

    // ==================== 操作日志 ====================

    @GetMapping("/logs")
    public List<OperationLog> getLogs() {
        return operationLogService.findAll();
    }

    // ==================== 配置模板 ====================

    @GetMapping("/templates")
    public List<ConfigTemplate> getTemplates() {
        return configTemplateService.findAll();
    }

    @PostMapping("/templates")
    public ResponseEntity<ConfigTemplate> createTemplate(@RequestBody ConfigTemplate template) {
        ConfigTemplate saved = configTemplateService.save(template);
        operationLogService.log("admin", "创建模板", template.getName(), "配置模板创建", "SUCCESS");
        return ResponseEntity.ok(saved);
    }

    @DeleteMapping("/templates/{id}")
    public ResponseEntity<Void> deleteTemplate(@PathVariable Long id) {
        configTemplateService.deleteById(id);
        return ResponseEntity.ok().build();
    }

    // ==================== 仪表盘统计 ====================

    @GetMapping("/dashboard/stats")
    public ResponseEntity<Map<String, Object>> getDashboardStats() {
        List<BaseStation> stations = baseStationService.findAll();
        Map<String, Object> stats = new HashMap<>();

        long onlineCount = stations.stream().filter(s -> "ONLINE".equals(s.getStatus())).count();
        long alarmCount = stations.stream().filter(s -> "ALARM".equals(s.getStatus())).count();
        long standbyCount = stations.stream().filter(s -> "STANDBY".equals(s.getStatus())).count();
        int totalUsers = stations.stream().mapToInt(s -> s.getConnectedUsers() != null ? s.getConnectedUsers() : 0).sum();
        double totalDownlink = stations.stream().mapToDouble(s -> s.getDownlinkTraffic() != null ? s.getDownlinkTraffic() : 0).sum();

        stats.put("totalStations", stations.size());
        stats.put("onlineCount", onlineCount);
        stats.put("alarmCount", alarmCount);
        stats.put("standbyCount", standbyCount);
        stats.put("totalUsers", totalUsers);
        stats.put("totalDownlink", Math.round(totalDownlink * 100.0) / 100.0);
        stats.put("unacknowledgedAlarms", alarmService.getUnacknowledgedCount());

        return ResponseEntity.ok(stats);
    }
}
