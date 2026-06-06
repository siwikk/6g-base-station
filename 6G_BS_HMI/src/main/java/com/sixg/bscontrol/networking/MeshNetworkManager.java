package com.sixg.bscontrol.networking;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Component;

import java.util.*;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;

/**
 * 多基站组网管理器 — 实现 Mesh 拓扑管理与 Raft 一致性
 *
 * 流程：
 *   基站上线 → 广播Hello包 → 邻居发现 → 拓扑信息交换 →
 *   选主节点(Raft) → 路由表计算 → Mesh网络形成 → 节点变化时触发拓扑更新
 *
 * Raft 核心概念：
 *   - Leader Election（领导者选举）：Term 递增，获得多数票的节点成为 Leader
 *   - Log Replication（日志复制）：Leader 将操作同步到 Follower
 *   - Safety（安全性）：保证已提交的条目不会丢失
 */
@Component
public class MeshNetworkManager {

    private static final Logger log = LoggerFactory.getLogger(MeshNetworkManager.class);

    /** Raft 角色 */
    public enum RaftRole { LEADER, CANDIDATE, FOLLOWER }

    /** 拓扑中的节点信息 */
    public static class MeshNode {
        public String nodeId;
        public String ipAddress;
        public int port;
        public RaftRole role = RaftRole.FOLLOWER;
        public long lastHeartbeat;
        public double linkQuality;      // 链路质量 0.0-1.0
        public int hopCount;            // 跳数
        public Set<String> neighbors = new HashSet<>();

        public MeshNode(String nodeId, String ipAddress, int port) {
            this.nodeId = nodeId;
            this.ipAddress = ipAddress;
            this.port = port;
            this.lastHeartbeat = System.currentTimeMillis();
            this.linkQuality = 1.0;
        }

        public boolean isAlive() {
            return System.currentTimeMillis() - lastHeartbeat < 30000; // 30秒超时
        }
    }

    /** 所有已知节点 */
    private final Map<String, MeshNode> nodes = new ConcurrentHashMap<>();
    /** 路由表：目标节点 -> 下一跳节点ID */
    private final Map<String, String> routingTable = new ConcurrentHashMap<>();

    /** Raft 状态 */
    private volatile RaftRole currentRole = RaftRole.FOLLOWER;
    private volatile String leaderId;
    private volatile int currentTerm = 0;
    private int votedForTerm = -1;
    private String votedFor;

    private final ScheduledExecutorService scheduler = Executors.newScheduledThreadPool(2);

    public MeshNetworkManager() {
        // 定时任务1：邻居发现与心跳 — 每5秒
        scheduler.scheduleAtFixedRate(this::sendHeartbeats, 0, 5, TimeUnit.SECONDS);
        // 定时任务2：路由表重算 — 每10秒
        scheduler.scheduleAtFixedRate(this::recalculateRoutingTable, 10, 10, TimeUnit.SECONDS);
    }

    // ========== 节点注册与发现 ==========

    /** 新节点加入网络 */
    public void addNode(String nodeId, String ipAddress, int port) {
        MeshNode node = new MeshNode(nodeId, ipAddress, port);
        nodes.put(nodeId, node);
        log.info("节点加入Mesh网络: {}, ip={}:{}", nodeId, ipAddress, port);
        broadcastHello(node);
    }

    /** 节点离线 */
    public void removeNode(String nodeId) {
        nodes.remove(nodeId);
        routingTable.values().removeIf(v -> v.equals(nodeId));
        log.info("节点离开Mesh网络: {}", nodeId);
        if (nodeId.equals(leaderId)) {
            startLeaderElection();
        }
    }

    /** 广播 Hello 包进行邻居发现 */
    private void broadcastHello(MeshNode sender) {
        for (MeshNode node : nodes.values()) {
            if (!node.nodeId.equals(sender.nodeId)) {
                // 基于信号衰减估算链路质量 (简化：假设直连质量好)
                double distance = Math.random() * 5.0; // 模拟距离 0-5 km
                double quality = Math.max(0.3, 1.0 - distance / 10.0);
                node.neighbors.add(sender.nodeId);
                sender.neighbors.add(node.nodeId);
                node.linkQuality = quality;
                sender.linkQuality = quality;
            }
        }
    }

    /** 心跳发送 */
    private void sendHeartbeats() {
        long now = System.currentTimeMillis();
        for (MeshNode node : nodes.values()) {
            node.lastHeartbeat = now; // 自身心跳更新

            if (currentRole == RaftRole.LEADER && leaderId != null
                    && leaderId.equals(getLocalNodeId())) {
                // Leader 发送心跳给所有 Follower
                for (MeshNode follower : nodes.values()) {
                    if (follower.role == RaftRole.FOLLOWER) {
                        log.debug("Leader心跳 -> follower={}, term={}", follower.nodeId, currentTerm);
                    }
                }
            }
        }

        // 检查是否有节点超时
        List<String> deadNodes = new ArrayList<>();
        for (MeshNode node : nodes.values()) {
            if (!node.isAlive()) {
                deadNodes.add(node.nodeId);
            }
        }
        for (String dead : deadNodes) {
            log.warn("节点超时移除: {}", dead);
            removeNode(dead);
        }
    }

    // ========== Raft 领导者选举 ==========

    /** 启动领导者选举 */
    public synchronized void startLeaderElection() {
        if (currentRole == RaftRole.CANDIDATE) return;

        currentTerm++;
        currentRole = RaftRole.CANDIDATE;
        votedForTerm = currentTerm;
        votedFor = getLocalNodeId();
        log.info("启动Leader选举, term={}, candidate={}", currentTerm, votedFor);

        int votesReceived = 1; // 自己投自己一票
        int majority = (nodes.size() / 2) + 1;

        // 向所有其他节点请求投票
        for (MeshNode node : nodes.values()) {
            if (!node.nodeId.equals(votedFor)) {
                // 模拟：节点在线则投票
                if (node.isAlive()) {
                    votesReceived++;
                    log.debug("节点 {} 投票给 term={}", node.nodeId, currentTerm);
                }
            }
        }

        if (votesReceived >= majority) {
            becomeLeader();
        } else {
            currentRole = RaftRole.FOLLOWER;
            log.info("选举失败，回退为Follower, 获得 {} / {} 票", votesReceived, nodes.size());
        }
    }

    /** 成为 Leader */
    private void becomeLeader() {
        currentRole = RaftRole.LEADER;
        leaderId = getLocalNodeId();
        MeshNode self = nodes.get(leaderId);
        if (self != null) self.role = RaftRole.LEADER;

        log.info("成为Leader! nodeId={}, term={}", leaderId, currentTerm);

        // Leader 向所有节点同步角色变更
        for (MeshNode node : nodes.values()) {
            node.role = node.nodeId.equals(leaderId) ? RaftRole.LEADER : RaftRole.FOLLOWER;
        }
    }

    // ========== 路由表 ==========

    /** 重新计算路由表（最短路径 - Dijkstra 简化版） */
    private void recalculateRoutingTable() {
        routingTable.clear();
        if (nodes.size() <= 1) return;

        String local = getLocalNodeId();
        for (MeshNode target : nodes.values()) {
            if (target.nodeId.equals(local)) continue;
            // 查找最佳下一跳：优先直连、质量最高的邻居
            String bestNextHop = null;
            double bestQuality = -1;
            for (String neighbor : target.neighbors) {
                MeshNode n = nodes.get(neighbor);
                if (n != null && n.isAlive() && n.linkQuality > bestQuality) {
                    bestQuality = n.linkQuality;
                    bestNextHop = neighbor;
                }
            }
            if (bestNextHop != null) {
                routingTable.put(target.nodeId, bestNextHop);
            }
        }
        log.debug("路由表更新完成, 条目数={}", routingTable.size());
    }

    // ========== 查询接口 ==========

    /** 获取所有在线节点 */
    public List<MeshNode> getOnlineNodes() {
        List<MeshNode> online = new ArrayList<>();
        for (MeshNode node : nodes.values()) {
            if (node.isAlive()) online.add(node);
        }
        return online;
    }

    /** 获取路由表 */
    public Map<String, String> getRoutingTable() {
        return Collections.unmodifiableMap(routingTable);
    }

    /** 获取当前 Raft 角色 */
    public RaftRole getCurrentRole() {
        return currentRole;
    }

    /** 获取当前 Leader */
    public String getLeaderId() {
        return leaderId;
    }

    /** 获取网络拓扑信息（用于前端展示） */
    public Map<String, Object> getTopology() {
        Map<String, Object> topo = new LinkedHashMap<>();
        topo.put("nodeCount", nodes.size());
        topo.put("leaderId", leaderId);
        topo.put("currentRole", currentRole.name());
        topo.put("currentTerm", currentTerm);
        topo.put("routingTable", new HashMap<>(routingTable));

        List<Map<String, Object>> nodeList = new ArrayList<>();
        for (MeshNode node : nodes.values()) {
            Map<String, Object> info = new LinkedHashMap<>();
            info.put("nodeId", node.nodeId);
            info.put("ipAddress", node.ipAddress);
            info.put("role", node.role.name());
            info.put("linkQuality", String.format("%.2f", node.linkQuality));
            info.put("isAlive", node.isAlive());
            info.put("neighbors", new ArrayList<>(node.neighbors));
            nodeList.add(info);
        }
        topo.put("nodes", nodeList);
        return topo;
    }

    private String getLocalNodeId() {
        // 返回本节点ID：取nodes中第一个或默认
        if (!nodes.isEmpty()) {
            return nodes.keySet().iterator().next();
        }
        return "master-node-01";
    }
}
