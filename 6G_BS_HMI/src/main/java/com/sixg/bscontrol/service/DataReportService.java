package com.sixg.bscontrol.service;

import com.google.gson.Gson;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.scheduling.annotation.Scheduled;
import org.springframework.stereotype.Service;

import java.net.URI;
import java.net.http.HttpClient;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.time.Duration;
import java.util.*;
import java.util.concurrent.ConcurrentLinkedQueue;

/**
 * 数据采集与上报服务
 *
 * 流程：定时器触发(每60s) → 采集基站KPI(流量/用户数/CPU等) →
 *        打包为JSON → 检查云端连接状态 →
 *        在线→HTTP POST上报 → 离线→缓存到本地队列 → 连接恢复→重传缓存数据
 */
@Service
public class DataReportService {

    private static final Logger log = LoggerFactory.getLogger(DataReportService.class);
    private static final Gson gson = new Gson();

    @Value("${cloud.report.url:http://cloud-monitor.sixg.com/api/report}")
    private String cloudReportUrl;

    @Value("${cloud.report.enabled:true}")
    private boolean reportEnabled;

    /** 离线缓存队列（断线重传） */
    private final Queue<Map<String, Object>> offlineCache = new ConcurrentLinkedQueue<>();
    private static final int MAX_CACHE_SIZE = 10000;

    private final HttpClient httpClient;
    private boolean cloudOnline = true;
    private int reportSuccessCount = 0;
    private int reportFailCount = 0;

    public DataReportService() {
        this.httpClient = HttpClient.newBuilder()
                .connectTimeout(Duration.ofSeconds(10))
                .build();
    }

    /**
     * 定时上报 — 每60秒执行一次
     */
    @Scheduled(fixedRate = 60000)
    public void scheduledReport() {
        if (!reportEnabled) return;

        Map<String, Object> kpiData = collectKpiData();
        reportData(kpiData);

        // 尝试重传离线缓存
        retryOfflineCache();
    }

    /**
     * 采集基站KPI数据
     */
    private Map<String, Object> collectKpiData() {
        Map<String, Object> data = new LinkedHashMap<>();
        data.put("timestamp", System.currentTimeMillis());
        data.put("stationId", "BS-6G-001");
        data.put("reportType", "KPI_PERIODIC");

        // 基站KPI
        Map<String, Object> kpi = new LinkedHashMap<>();
        kpi.put("status", "ONLINE");
        kpi.put("signalStrengthDbm", -45 + Math.random() * 10 - 5);
        kpi.put("connectedUsers", 120 + (int)(Math.random() * 30));
        kpi.put("uplinkTrafficMbps", 450 + Math.random() * 100);
        kpi.put("downlinkTrafficMbps", 1200 + Math.random() * 300);
        kpi.put("cpuUsagePercent", 35 + Math.random() * 20);
        kpi.put("memoryUsagePercent", 55 + Math.random() * 15);
        kpi.put("temperatureC", 40 + Math.random() * 8);
        kpi.put("powerConsumptionW", 280 + Math.random() * 50);
        kpi.put("packetLossRate", Math.random() * 0.01);
        kpi.put("latencyMs", 5 + Math.random() * 15);

        data.put("kpi", kpi);

        // 告警摘要
        Map<String, Object> alarmSummary = new LinkedHashMap<>();
        alarmSummary.put("critical", (int)(Math.random() * 2));
        alarmSummary.put("warning", (int)(Math.random() * 5));
        alarmSummary.put("info", (int)(Math.random() * 10));
        data.put("alarmSummary", alarmSummary);

        return data;
    }

    /**
     * 上报数据到云端
     */
    public boolean reportData(Map<String, Object> data) {
        if (cloudReportUrl == null || cloudReportUrl.isEmpty()) {
            log.warn("云端上报URL未配置");
            return false;
        }

        try {
            String json = gson.toJson(data);

            HttpRequest request = HttpRequest.newBuilder()
                    .uri(URI.create(cloudReportUrl))
                    .header("Content-Type", "application/json")
                    .header("X-Station-Id", "BS-6G-001")
                    .POST(HttpRequest.BodyPublishers.ofString(json))
                    .timeout(Duration.ofSeconds(15))
                    .build();

            HttpResponse<String> response = httpClient.send(request,
                    HttpResponse.BodyHandlers.ofString());

            if (response.statusCode() == 200) {
                reportSuccessCount++;
                cloudOnline = true;
                log.debug("数据上报成功: {} bytes", json.length());
                return true;
            } else {
                reportFailCount++;
                log.warn("数据上报失败, HTTP {}", response.statusCode());
                cacheForRetry(data);
                return false;
            }
        } catch (Exception e) {
            reportFailCount++;
            cloudOnline = false;
            log.error("数据上报异常, 缓存到离线队列: {}", e.getMessage());
            cacheForRetry(data);
            return false;
        }
    }

    /**
     * 缓存数据用于断线重传
     */
    private void cacheForRetry(Map<String, Object> data) {
        if (offlineCache.size() >= MAX_CACHE_SIZE) {
            offlineCache.poll(); // 丢弃最旧的数据
        }
        offlineCache.offer(data);
        log.info("离线缓存数据, 队列大小={}", offlineCache.size());
    }

    /**
     * 重传离线缓存数据
     */
    private void retryOfflineCache() {
        if (!cloudOnline || offlineCache.isEmpty()) return;

        int retryCount = 0;
        int successCount = 0;

        while (!offlineCache.isEmpty() && retryCount < 50) {
            Map<String, Object> data = offlineCache.peek();
            if (reportData(data)) {
                offlineCache.poll();
                successCount++;
            } else {
                break; // 连接仍不可用，停止重试
            }
            retryCount++;
        }

        if (successCount > 0) {
            log.info("离线重传完成: {} 条, 剩余 {} 条", successCount, offlineCache.size());
        }
    }

    /**
     * 获取上报统计
     */
    public Map<String, Object> getReportStats() {
        Map<String, Object> stats = new LinkedHashMap<>();
        stats.put("cloudOnline", cloudOnline);
        stats.put("successCount", reportSuccessCount);
        stats.put("failCount", reportFailCount);
        stats.put("cacheSize", offlineCache.size());
        return stats;
    }

    /**
     * 手动触发上报
     */
    public Map<String, Object> manualReport() {
        Map<String, Object> data = collectKpiData();
        boolean success = reportData(data);
        Map<String, Object> result = new LinkedHashMap<>();
        result.put("success", success);
        result.put("data", data);
        return result;
    }
}
