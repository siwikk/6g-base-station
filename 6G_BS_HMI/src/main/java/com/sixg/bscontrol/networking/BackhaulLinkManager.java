package com.sixg.bscontrol.networking;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Component;

import java.util.*;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * 回传链路管理器 — 卫星/光纤/微波回传自动切换与负载均衡
 *
 * 算法：
 *   实时检测各链路延迟/带宽/丢包率 → 计算链路质量评分 →
 *   主链路可用→走主链路 → 主链路故障→切换到最佳备用链路 →
 *   多条链路可用→加权轮询分发流量 → 链路恢复后自动回切
 */
@Component
public class BackhaulLinkManager {

    private static final Logger log = LoggerFactory.getLogger(BackhaulLinkManager.class);

    /** 链路类型 */
    public enum LinkType {
        SATELLITE("卫星链路"),     // 延迟高、带宽中等、覆盖广
        FIBER("光纤链路"),         // 延迟低、带宽大、可靠性高
        MICROWAVE("微波链路"),     // 延迟低、带宽中等、视距要求
        CELLULAR("蜂窝回传");      // 延迟中等、带宽小、移动性好

        public final String label;
        LinkType(String label) { this.label = label; }
    }

    /** 链路状态 */
    public static class LinkStatus {
        public final LinkType type;
        public volatile boolean active;
        public volatile double latencyMs;       // 延迟(ms)
        public volatile double bandwidthMbps;   // 带宽(Mbps)
        public volatile double packetLossRate;  // 丢包率(0-1)
        public volatile double qualityScore;    // 综合质量评分(0-1)
        public volatile long lastCheckTime;
        public AtomicInteger requestCount = new AtomicInteger(0);

        public LinkStatus(LinkType type) {
            this.type = type;
            this.active = true;
            this.lastCheckTime = System.currentTimeMillis();
            // 默认参数
            switch (type) {
                case FIBER:     this.latencyMs = 5;  this.bandwidthMbps = 10000; this.packetLossRate = 0.0001; break;
                case MICROWAVE: this.latencyMs = 10; this.bandwidthMbps = 1000;  this.packetLossRate = 0.001;  break;
                case SATELLITE: this.latencyMs = 250;this.bandwidthMbps = 500;   this.packetLossRate = 0.005;  break;
                case CELLULAR:  this.latencyMs = 30; this.bandwidthMbps = 100;   this.packetLossRate = 0.01;   break;
            }
            updateQualityScore();
        }

        /** 更新链路质量评分 */
        public void updateQualityScore() {
            // 加权评分：延迟30% + 带宽40% + 丢包率30%
            double latencyScore = Math.max(0, 1.0 - latencyMs / 500.0);
            double bandwidthScore = Math.min(1.0, bandwidthMbps / 10000.0);
            double packetLossScore = Math.max(0, 1.0 - packetLossRate * 10.0);
            this.qualityScore = latencyScore * 0.3 + bandwidthScore * 0.4 + packetLossScore * 0.3;
        }

        /** 模拟链路质量检测 */
        public void simulateQualityCheck() {
            // 随机波动，模拟真实链路变化
            latencyMs = Math.max(1, latencyMs + (Math.random() - 0.5) * 20);
            packetLossRate = Math.max(0, Math.min(0.1, packetLossRate + (Math.random() - 0.5) * 0.01));
            // 1% 概率链路故障
            if (Math.random() < 0.01) {
                active = false;
                log.warn("链路故障: {}", type.label);
            } else if (!active && Math.random() < 0.3) {
                active = true; // 30% 概率自动恢复
                log.info("链路恢复: {}", type.label);
            }
            lastCheckTime = System.currentTimeMillis();
            updateQualityScore();
        }
    }

    /** 所有回传链路 */
    private final Map<LinkType, LinkStatus> links = new ConcurrentHashMap<>();
    /** 当前活跃的主链路 */
    private volatile LinkType activeLink;
    /** 加权轮询索引 */
    private final AtomicInteger roundRobinIndex = new AtomicInteger(0);

    private final ScheduledExecutorService scheduler = Executors.newScheduledThreadPool(1);

    public BackhaulLinkManager() {
        // 初始化所有链路类型
        for (LinkType type : LinkType.values()) {
            links.put(type, new LinkStatus(type));
        }
        // 默认选择光纤作为主链路
        activeLink = LinkType.FIBER;

        // 每3秒检测链路质量
        scheduler.scheduleAtFixedRate(this::checkAllLinks, 0, 3, TimeUnit.SECONDS);
    }

    /** 检测所有链路质量并自动切换 */
    private void checkAllLinks() {
        LinkType bestLink = null;
        double bestScore = -1;

        for (LinkStatus status : links.values()) {
            status.simulateQualityCheck();

            if (status.active && status.qualityScore > bestScore) {
                bestScore = status.qualityScore;
                bestLink = status.type;
            }
        }

        // 主链路切换逻辑
        if (bestLink != null && bestLink != activeLink) {
            LinkStatus oldLink = links.get(activeLink);
            LinkStatus newLink = links.get(bestLink);

            // 只有新链路质量显著优于当前链路(提升>20%)才切换，避免频繁抖动
            if (oldLink == null || !oldLink.active
                    || newLink.qualityScore > oldLink.qualityScore * 1.2) {
                log.info("回传链路切换: {} -> {} (质量 {:.2f} -> {:.2f})",
                        activeLink.label, bestLink.label,
                        oldLink != null ? oldLink.qualityScore : 0,
                        newLink.qualityScore);
                activeLink = bestLink;
            }
        }

        if (bestLink == null) {
            log.error("所有回传链路均不可用！");
        }
    }

    /** 获取当前最佳回传链路（加权轮询） */
    public LinkType getBestLink() {
        // 收集所有可用链路
        List<LinkStatus> availableLinks = new ArrayList<>();
        for (LinkStatus status : links.values()) {
            if (status.active && status.qualityScore > 0.3) {
                availableLinks.add(status);
            }
        }

        if (availableLinks.isEmpty()) {
            return activeLink; // 回退到主链路
        }

        // 加权轮询：质量越高，被选中概率越大
        double totalWeight = availableLinks.stream().mapToDouble(l -> l.qualityScore).sum();
        double random = Math.random() * totalWeight;
        double cumulative = 0;
        for (LinkStatus link : availableLinks) {
            cumulative += link.qualityScore;
            if (random <= cumulative) {
                link.requestCount.incrementAndGet();
                return link.type;
            }
        }

        return availableLinks.get(availableLinks.size() - 1).type;
    }

    // ========== 查询接口 ==========

    /** 获取所有链路状态 */
    public List<LinkStatus> getAllLinkStatus() {
        return new ArrayList<>(links.values());
    }

    /** 获取当前活跃主链路 */
    public LinkType getActiveLink() {
        return activeLink;
    }

    /** 手动指定主链路 */
    public void setActiveLink(LinkType type) {
        LinkStatus status = links.get(type);
        if (status != null && status.active) {
            activeLink = type;
            log.info("手动切换回传链路为: {}", type.label);
        }
    }

    /** 获取链路聚合统计 */
    public Map<String, Object> getLinkStats() {
        Map<String, Object> stats = new LinkedHashMap<>();
        stats.put("activeLink", activeLink.name());
        stats.put("activeLinkLabel", activeLink.label);

        List<Map<String, Object>> detail = new ArrayList<>();
        for (LinkStatus s : links.values()) {
            Map<String, Object> info = new LinkedHashMap<>();
            info.put("type", s.type.name());
            info.put("label", s.type.label);
            info.put("active", s.active);
            info.put("latencyMs", String.format("%.1f", s.latencyMs));
            info.put("bandwidthMbps", String.format("%.0f", s.bandwidthMbps));
            info.put("packetLossRate", String.format("%.4f", s.packetLossRate));
            info.put("qualityScore", String.format("%.4f", s.qualityScore));
            info.put("requestCount", s.requestCount.get());
            detail.add(info);
        }
        stats.put("links", detail);
        return stats;
    }
}
