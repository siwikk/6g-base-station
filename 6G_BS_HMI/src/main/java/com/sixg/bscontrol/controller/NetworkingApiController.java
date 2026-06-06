package com.sixg.bscontrol.controller;

import com.sixg.bscontrol.networking.BackhaulLinkManager;
import com.sixg.bscontrol.networking.MeshNetworkManager;
import com.sixg.bscontrol.networking.NetworkSliceManager;
import com.sixg.bscontrol.security.CryptoChannelService;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.*;

import java.util.*;

/**
 * 组网与安全管理 API 控制器
 * 提供 Mesh网络拓扑、回传链路、网络切片、加密通道等接口
 */
@RestController
@RequestMapping("/api/networking")
public class NetworkingApiController {

    @Autowired(required = false)
    private MeshNetworkManager meshNetworkManager;

    @Autowired(required = false)
    private BackhaulLinkManager backhaulLinkManager;

    @Autowired(required = false)
    private NetworkSliceManager networkSliceManager;

    @Autowired(required = false)
    private CryptoChannelService cryptoChannelService;

    // ========== Mesh 组网 ==========

    @GetMapping("/mesh/topology")
    public ResponseEntity<Map<String, Object>> getMeshTopology() {
        if (meshNetworkManager == null) {
            return ResponseEntity.ok(Map.of("status", "not_available"));
        }
        return ResponseEntity.ok(meshNetworkManager.getTopology());
    }

    @GetMapping("/mesh/nodes")
    public ResponseEntity<List<?>> getMeshNodes() {
        if (meshNetworkManager == null) {
            return ResponseEntity.ok(List.of());
        }
        return ResponseEntity.ok(meshNetworkManager.getOnlineNodes());
    }

    @PostMapping("/mesh/nodes")
    public ResponseEntity<Map<String, String>> addMeshNode(
            @RequestBody Map<String, Object> body) {
        if (meshNetworkManager == null) {
            return ResponseEntity.badRequest().body(Map.of("error", "not_available"));
        }
        String nodeId = (String) body.get("nodeId");
        String ipAddress = (String) body.get("ipAddress");
        int port = body.containsKey("port") ? ((Number) body.get("port")).intValue() : 9090;
        meshNetworkManager.addNode(nodeId, ipAddress, port);
        return ResponseEntity.ok(Map.of("status", "added", "nodeId", nodeId));
    }

    @DeleteMapping("/mesh/nodes/{nodeId}")
    public ResponseEntity<Map<String, String>> removeMeshNode(@PathVariable String nodeId) {
        if (meshNetworkManager == null) {
            return ResponseEntity.badRequest().body(Map.of("error", "not_available"));
        }
        meshNetworkManager.removeNode(nodeId);
        return ResponseEntity.ok(Map.of("status", "removed", "nodeId", nodeId));
    }

    @PostMapping("/mesh/election")
    public ResponseEntity<Map<String, String>> triggerElection() {
        if (meshNetworkManager == null) {
            return ResponseEntity.badRequest().body(Map.of("error", "not_available"));
        }
        meshNetworkManager.startLeaderElection();
        return ResponseEntity.ok(Map.of("status", "election_started"));
    }

    // ========== 回传链路 ==========

    @GetMapping("/backhaul/status")
    public ResponseEntity<Map<String, Object>> getBackhaulStatus() {
        if (backhaulLinkManager == null) {
            return ResponseEntity.ok(Map.of("status", "not_available"));
        }
        return ResponseEntity.ok(backhaulLinkManager.getLinkStats());
    }

    @PostMapping("/backhaul/switch")
    public ResponseEntity<Map<String, String>> switchBackhaulLink(
            @RequestBody Map<String, String> body) {
        if (backhaulLinkManager == null) {
            return ResponseEntity.badRequest().body(Map.of("error", "not_available"));
        }
        String linkType = body.get("linkType");
        try {
            BackhaulLinkManager.LinkType type = BackhaulLinkManager.LinkType.valueOf(linkType);
            backhaulLinkManager.setActiveLink(type);
            return ResponseEntity.ok(Map.of("status", "switched", "linkType", linkType));
        } catch (IllegalArgumentException e) {
            return ResponseEntity.badRequest().body(Map.of("error", "invalid_link_type"));
        }
    }

    // ========== 网络切片 ==========

    @GetMapping("/slices")
    public ResponseEntity<Map<String, Object>> getSlices() {
        if (networkSliceManager == null) {
            return ResponseEntity.ok(Map.of("status", "not_available"));
        }
        return ResponseEntity.ok(networkSliceManager.getResourceUsage());
    }

    @PostMapping("/slices/{sliceId}/activate")
    public ResponseEntity<Map<String, Object>> activateSlice(@PathVariable String sliceId) {
        if (networkSliceManager == null) {
            return ResponseEntity.badRequest().body(Map.of("error", "not_available"));
        }
        boolean success = networkSliceManager.activateSlice(sliceId);
        return ResponseEntity.ok(Map.of("sliceId", sliceId, "activated", success));
    }

    @PostMapping("/slices/{sliceId}/deactivate")
    public ResponseEntity<Map<String, Object>> deactivateSlice(@PathVariable String sliceId) {
        if (networkSliceManager == null) {
            return ResponseEntity.badRequest().body(Map.of("error", "not_available"));
        }
        networkSliceManager.deactivateSlice(sliceId);
        return ResponseEntity.ok(Map.of("sliceId", sliceId, "deactivated", true));
    }

    // ========== 加密通道 ==========

    @GetMapping("/crypto/sessions")
    public ResponseEntity<Map<String, Object>> getCryptoSessions() {
        if (cryptoChannelService == null) {
            return ResponseEntity.ok(Map.of("status", "not_available"));
        }
        return ResponseEntity.ok(Map.of(
            "activeSessions", cryptoChannelService.getActiveSessionCount()
        ));
    }

    @PostMapping("/crypto/key-exchange")
    public ResponseEntity<Map<String, String>> performKeyExchange(
            @RequestBody Map<String, String> body) {
        if (cryptoChannelService == null) {
            return ResponseEntity.badRequest().body(Map.of("error", "not_available"));
        }
        String peerPublicKey = body.get("peerPublicKey");
        String sessionId = cryptoChannelService.performKeyExchange(peerPublicKey);
        return ResponseEntity.ok(Map.of("sessionId", sessionId));
    }

    @DeleteMapping("/crypto/sessions/{sessionId}")
    public ResponseEntity<Map<String, String>> destroySession(@PathVariable String sessionId) {
        if (cryptoChannelService == null) {
            return ResponseEntity.badRequest().body(Map.of("error", "not_available"));
        }
        cryptoChannelService.destroySession(sessionId);
        return ResponseEntity.ok(Map.of("status", "destroyed", "sessionId", sessionId));
    }

    // ========== 控制信道 ==========

    @GetMapping("/control-channel/status")
    public ResponseEntity<Map<String, Object>> getControlChannelStatus() {
        Map<String, Object> status = new LinkedHashMap<>();
        status.put("onlineClients",
            com.sixg.bscontrol.networking.ControlChannelHandler.getOnlineClientCount());
        return ResponseEntity.ok(status);
    }
}
