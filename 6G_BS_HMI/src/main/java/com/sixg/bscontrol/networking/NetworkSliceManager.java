package com.sixg.bscontrol.networking;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Component;

import java.util.*;
import java.util.concurrent.ConcurrentHashMap;

/**
 * 网络切片管理器 — 按业务类型（eMBB/uRLLC/mMTC）分配切片资源
 *
 * 算法：资源预留策略、切片隔离算法
 *
 * 流程：
 *   业务请求 → 识别切片类型(eMBB大带宽/uRLLC低延迟/mMTC海量连接) →
 *   检查资源配额 → 分配虚拟资源 → 配置QoS策略 → 切片激活 → 业务接入
 */
@Component
public class NetworkSliceManager {

    private static final Logger log = LoggerFactory.getLogger(NetworkSliceManager.class);

    /** 切片类型 */
    public enum SliceType {
        eMBB("增强移动宽带",    "大带宽、高速率，适合VR/AR/4K视频"),
        uRLLC("超可靠低延迟通信", "极低延迟(<1ms)、高可靠性，适合自动驾驶/远程手术"),
        mMTC("海量机器类通信",   "海量连接、低功耗，适合IoT传感器网络");

        public final String label;
        public final String description;

        SliceType(String label, String description) {
            this.label = label;
            this.description = description;
        }
    }

    /** 切片实例 */
    public static class SliceInstance {
        public String sliceId;
        public SliceType type;
        public double allocatedBandwidthMhz;   // 分配带宽 (MHz)
        public int maxConnections;              // 最大连接数
        public double maxLatencyMs;             // 最大延迟 (ms)
        public double guaranteedThroughputMbps; // 保证吞吐量 (Mbps)
        public boolean active;
        public long createdAt;

        public SliceInstance(String sliceId, SliceType type) {
            this.sliceId = sliceId;
            this.type = type;
            this.active = false;
            this.createdAt = System.currentTimeMillis();
        }
    }

    /** 总资源池 */
    private double totalBandwidthMhz = 800.0;   // 6G 总可用带宽
    private int totalConnections = 1000000;       // 最大总连接数

    /** 已分配资源 */
    private double allocatedBandwidthMhz = 0;
    private int allocatedConnections = 0;

    /** 所有切片实例 */
    private final Map<String, SliceInstance> slices = new ConcurrentHashMap<>();

    /** 默认切片配额（占总资源比例） */
    private static final double EMB_BANDWIDTH_RATIO = 0.5;   // eMBB 占 50%
    private static final double URLLC_BANDWIDTH_RATIO = 0.3;  // uRLLC 占 30%
    private static final double MMTC_BANDWIDTH_RATIO = 0.2;   // mMTC 占 20%

    /** QoS 策略 */
    public static class QoSPolicy {
        public int priority;        // 优先级 1-5 (1最高)
        public int dscp;            // DSCP 标记
        public boolean preemption;  // 是否允许抢占

        public QoSPolicy(int priority, int dscp, boolean preemption) {
            this.priority = priority;
            this.dscp = dscp;
            this.preemption = preemption;
        }
    }

    public NetworkSliceManager() {
        // 创建默认切片
        createSlice("slice-embb-01", SliceType.eMBB);
        createSlice("slice-urllc-01", SliceType.uRLLC);
        createSlice("slice-mmtc-01", SliceType.mMTC);
    }

    /** 创建切片 */
    public SliceInstance createSlice(String sliceId, SliceType type) {
        if (slices.containsKey(sliceId)) {
            log.warn("切片已存在: {}", sliceId);
            return slices.get(sliceId);
        }

        SliceInstance slice = new SliceInstance(sliceId, type);

        // 按类型分配默认资源
        switch (type) {
            case eMBB:
                slice.allocatedBandwidthMhz = totalBandwidthMhz * EMB_BANDWIDTH_RATIO;
                slice.maxConnections = (int)(totalConnections * 0.3);
                slice.maxLatencyMs = 10.0;
                slice.guaranteedThroughputMbps = 1000.0;
                break;
            case uRLLC:
                slice.allocatedBandwidthMhz = totalBandwidthMhz * URLLC_BANDWIDTH_RATIO;
                slice.maxConnections = (int)(totalConnections * 0.1);
                slice.maxLatencyMs = 1.0;
                slice.guaranteedThroughputMbps = 100.0;
                break;
            case mMTC:
                slice.allocatedBandwidthMhz = totalBandwidthMhz * MMTC_BANDWIDTH_RATIO;
                slice.maxConnections = (int)(totalConnections * 0.6);
                slice.maxLatencyMs = 100.0;
                slice.guaranteedThroughputMbps = 10.0;
                break;
        }

        slices.put(sliceId, slice);
        log.info("切片创建: {} ({}), 带宽={}MHz, 最大连接={}",
                sliceId, type.label, slice.allocatedBandwidthMhz, slice.maxConnections);
        return slice;
    }

    /** 激活切片 */
    public boolean activateSlice(String sliceId) {
        SliceInstance slice = slices.get(sliceId);
        if (slice == null) {
            log.warn("切片不存在: {}", sliceId);
            return false;
        }

        // 检查资源配额
        double newBandwidth = allocatedBandwidthMhz + slice.allocatedBandwidthMhz;
        int newConnections = allocatedConnections + slice.maxConnections;

        if (newBandwidth > totalBandwidthMhz) {
            log.error("带宽资源不足: 需要={}MHz, 剩余={}MHz",
                    slice.allocatedBandwidthMhz, totalBandwidthMhz - allocatedBandwidthMhz);
            return false;
        }

        if (newConnections > totalConnections) {
            log.error("连接资源不足: 需要={}, 剩余={}",
                    slice.maxConnections, totalConnections - allocatedConnections);
            return false;
        }

        allocatedBandwidthMhz = newBandwidth;
        allocatedConnections = newConnections;
        slice.active = true;

        log.info("切片激活: {} ({}), 已分配带宽={}MHz, 已分配连接={}",
                sliceId, slice.type.label, allocatedBandwidthMhz, allocatedConnections);
        return true;
    }

    /** 停用切片 */
    public void deactivateSlice(String sliceId) {
        SliceInstance slice = slices.get(sliceId);
        if (slice != null && slice.active) {
            allocatedBandwidthMhz -= slice.allocatedBandwidthMhz;
            allocatedConnections -= slice.maxConnections;
            slice.active = false;
            log.info("切片停用: {}", sliceId);
        }
    }

    /** 获取对应业务类型的 QoS 策略 */
    public QoSPolicy getQoSPolicy(SliceType type) {
        switch (type) {
            case uRLLC:
                return new QoSPolicy(1, 46, true);   // 最高优先级，EF转发，可抢占
            case eMBB:
                return new QoSPolicy(3, 34, false);  // 中等优先级，AF转发
            case mMTC:
                return new QoSPolicy(5, 10, false);  // 低优先级，BE转发
            default:
                return new QoSPolicy(4, 0, false);
        }
    }

    /** 按业务类型查找最佳切片 */
    public SliceInstance findBestSlice(SliceType type) {
        return slices.values().stream()
                .filter(s -> s.type == type && s.active)
                .findFirst()
                .orElse(null);
    }

    /** 资源隔离检查：确保切片间资源不互相干扰 */
    public boolean verifyIsolation() {
        double total = slices.values().stream()
                .filter(s -> s.active)
                .mapToDouble(s -> s.allocatedBandwidthMhz)
                .sum();
        return total <= totalBandwidthMhz * 1.01; // 允许1%容差
    }

    // ========== 查询接口 ==========

    /** 获取所有切片信息 */
    public List<SliceInstance> getAllSlices() {
        return new ArrayList<>(slices.values());
    }

    /** 获取资源使用情况 */
    public Map<String, Object> getResourceUsage() {
        Map<String, Object> usage = new LinkedHashMap<>();
        usage.put("totalBandwidthMhz", totalBandwidthMhz);
        usage.put("allocatedBandwidthMhz", allocatedBandwidthMhz);
        usage.put("remainingBandwidthMhz", totalBandwidthMhz - allocatedBandwidthMhz);
        usage.put("totalConnections", totalConnections);
        usage.put("allocatedConnections", allocatedConnections);
        usage.put("remainingConnections", totalConnections - allocatedConnections);
        usage.put("usagePercent", String.format("%.1f%%",
                allocatedBandwidthMhz / totalBandwidthMhz * 100));

        List<Map<String, Object>> sliceDetails = new ArrayList<>();
        for (SliceInstance s : slices.values()) {
            Map<String, Object> info = new LinkedHashMap<>();
            info.put("sliceId", s.sliceId);
            info.put("type", s.type.name());
            info.put("label", s.type.label);
            info.put("active", s.active);
            info.put("bandwidthMhz", s.allocatedBandwidthMhz);
            info.put("maxConnections", s.maxConnections);
            info.put("maxLatencyMs", s.maxLatencyMs);
            info.put("guaranteedThroughputMbps", s.guaranteedThroughputMbps);
            QoSPolicy qos = getQoSPolicy(s.type);
            info.put("qosPriority", qos.priority);
            sliceDetails.add(info);
        }
        usage.put("slices", sliceDetails);
        return usage;
    }
}
