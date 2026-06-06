package com.sixg.bscontrol.networking;

/**
 * Protobuf 消息定义（手动构造，生产环境请使用 protoc 编译 .proto 文件）
 *
 * 控制信道信令消息格式：
 *   message ControlMessage {
 *     required uint32 msg_id      = 1;  // 消息序列号
 *     required MsgType msg_type   = 2;  // 消息类型
 *     optional bytes payload      = 3;  // JSON 业务负载
 *     optional int64 timestamp    = 4;  // 时间戳(ms)
 *     optional string station_id  = 5;  // 基站ID
 *     optional string auth_token  = 6;  // 认证令牌
 *   }
 */
public class ControlMessageProto {

    public enum MsgType {
        /** 认证请求 */
        AUTH_REQ(1),
        /** 认证响应 */
        AUTH_RESP(2),
        /** 心跳 (Ping) */
        HEARTBEAT_PING(3),
        /** 心跳响应 (Pong) */
        HEARTBEAT_PONG(4),
        /** 控制指令 */
        COMMAND(5),
        /** 指令响应 */
        COMMAND_RESP(6),
        /** 状态上报 */
        STATUS_REPORT(7),
        /** 配置下发 */
        CONFIG_PUSH(8),
        /** OTA 固件传输 */
        OTA_DATA(9);

        private final int code;

        MsgType(int code) {
            this.code = code;
        }

        public int getCode() {
            return code;
        }

        public static MsgType fromCode(int code) {
            for (MsgType t : values()) {
                if (t.code == code) return t;
            }
            return null;
        }
    }

    /**
     * 控制消息 POJO（模拟 Protobuf 生成类）
     */
    public static class ControlMessage {
        private int msgId;
        private MsgType msgType;
        private byte[] payload;
        private long timestamp;
        private String stationId;
        private String authToken;

        public ControlMessage() {
            this.timestamp = System.currentTimeMillis();
        }

        public int getMsgId() { return msgId; }
        public void setMsgId(int msgId) { this.msgId = msgId; }

        public MsgType getMsgType() { return msgType; }
        public void setMsgType(MsgType msgType) { this.msgType = msgType; }

        public byte[] getPayload() { return payload; }
        public void setPayload(byte[] payload) { this.payload = payload; }

        public long getTimestamp() { return timestamp; }
        public void setTimestamp(long timestamp) { this.timestamp = timestamp; }

        public String getStationId() { return stationId; }
        public void setStationId(String stationId) { this.stationId = stationId; }

        public String getAuthToken() { return authToken; }
        public void setAuthToken(String authToken) { this.authToken = authToken; }

        public static ControlMessage getDefaultInstance() {
            return new ControlMessage();
        }

        @Override
        public String toString() {
            return String.format("ControlMessage{id=%d, type=%s, station=%s, ts=%d}",
                    msgId, msgType, stationId, timestamp);
        }
    }
}
