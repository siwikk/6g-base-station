package com.sixg.bscontrol.networking;

import io.netty.channel.ChannelHandlerContext;
import io.netty.channel.SimpleChannelInboundHandler;
import io.netty.handler.timeout.IdleStateEvent;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import java.util.Map;
import java.util.UUID;
import java.util.concurrent.ConcurrentHashMap;

/**
 * 控制信道 Netty 业务处理器
 * 处理：认证鉴权、心跳保活、信令编解码、业务分发、断线自动重连
 */
@ChannelHandler.Sharable
public class ControlChannelHandler extends SimpleChannelInboundHandler<ControlMessageProto.ControlMessage> {

    private static final Logger log = LoggerFactory.getLogger(ControlChannelHandler.class);

    /** 已认证的客户端连接：channelId -> stationId */
    private static final Map<String, String> authenticatedClients = new ConcurrentHashMap<>();
    /** 客户端连接：channelId -> ChannelHandlerContext */
    private static final Map<String, ChannelHandlerContext> clientChannels = new ConcurrentHashMap<>();

    private String channelId;

    @Override
    public void channelActive(ChannelHandlerContext ctx) {
        channelId = UUID.randomUUID().toString().substring(0, 8);
        clientChannels.put(channelId, ctx);
        log.info("客户端连接建立, channelId={}, remote={}", channelId, ctx.channel().remoteAddress());
    }

    @Override
    public void channelInactive(ChannelHandlerContext ctx) {
        String stationId = authenticatedClients.remove(channelId);
        clientChannels.remove(channelId);
        log.info("客户端断开连接, channelId={}, stationId={}", channelId, stationId);
    }

    @Override
    protected void channelRead0(ChannelHandlerContext ctx, ControlMessageProto.ControlMessage msg) {
        ControlMessageProto.MsgType msgType = msg.getMsgType();
        log.debug("收到消息: {}", msg);

        switch (msgType) {
            case AUTH_REQ:
                handleAuth(ctx, msg);
                break;
            case HEARTBEAT_PING:
                handleHeartbeat(ctx, msg);
                break;
            case COMMAND:
                handleCommand(ctx, msg);
                break;
            case STATUS_REPORT:
                handleStatusReport(ctx, msg);
                break;
            default:
                log.warn("未知消息类型: {}", msgType);
        }
    }

    /** 认证处理 */
    private void handleAuth(ChannelHandlerContext ctx, ControlMessageProto.ControlMessage msg) {
        String token = msg.getAuthToken();
        String stationId = msg.getStationId();

        // 简易认证：token 非空且 stationId 非空即通过
        if (token != null && !token.isEmpty() && stationId != null && !stationId.isEmpty()) {
            authenticatedClients.put(channelId, stationId);
            log.info("客户端认证成功, stationId={}", stationId);

            ControlMessageProto.ControlMessage resp = new ControlMessageProto.ControlMessage();
            resp.setMsgType(ControlMessageProto.MsgType.AUTH_RESP);
            resp.setMsgId(msg.getMsgId() + 1);
            resp.setStationId(stationId);
            resp.setPayload("{\"result\":\"ok\"}".getBytes());
            ctx.writeAndFlush(resp);
        } else {
            log.warn("客户端认证失败, channelId={}", channelId);
            ControlMessageProto.ControlMessage resp = new ControlMessageProto.ControlMessage();
            resp.setMsgType(ControlMessageProto.MsgType.AUTH_RESP);
            resp.setMsgId(msg.getMsgId() + 1);
            resp.setPayload("{\"result\":\"fail\",\"reason\":\"invalid_credentials\"}".getBytes());
            ctx.writeAndFlush(resp);
            ctx.close();
        }
    }

    /** 心跳处理 */
    private void handleHeartbeat(ChannelHandlerContext ctx, ControlMessageProto.ControlMessage msg) {
        ControlMessageProto.ControlMessage resp = new ControlMessageProto.ControlMessage();
        resp.setMsgType(ControlMessageProto.MsgType.HEARTBEAT_PONG);
        resp.setMsgId(msg.getMsgId() + 1);
        resp.setTimestamp(System.currentTimeMillis());
        ctx.writeAndFlush(resp);
    }

    /** 控制指令处理 */
    private void handleCommand(ChannelHandlerContext ctx, ControlMessageProto.ControlMessage msg) {
        String payload = msg.getPayload() != null ? new String(msg.getPayload()) : "";
        log.info("收到控制指令: stationId={}, payload={}", msg.getStationId(), payload);

        ControlMessageProto.ControlMessage resp = new ControlMessageProto.ControlMessage();
        resp.setMsgType(ControlMessageProto.MsgType.COMMAND_RESP);
        resp.setMsgId(msg.getMsgId() + 1);
        resp.setStationId(msg.getStationId());
        resp.setPayload("{\"result\":\"executed\",\"cmd\":\"" + payload + "\"}".getBytes());
        ctx.writeAndFlush(resp);
    }

    /** 状态上报处理 */
    private void handleStatusReport(ChannelHandlerContext ctx, ControlMessageProto.ControlMessage msg) {
        String payload = msg.getPayload() != null ? new String(msg.getPayload()) : "";
        log.info("收到状态上报: stationId={}, data={}", msg.getStationId(), payload);

        ControlMessageProto.ControlMessage resp = new ControlMessageProto.ControlMessage();
        resp.setMsgType(ControlMessageProto.MsgType.COMMAND_RESP);
        resp.setMsgId(msg.getMsgId() + 1);
        resp.setStationId(msg.getStationId());
        resp.setPayload("{\"ack\":\"received\"}".getBytes());
        ctx.writeAndFlush(resp);
    }

    /** 空闲检测：30秒无读触发心跳检测 */
    @Override
    public void userEventTriggered(ChannelHandlerContext ctx, Object evt) {
        if (evt instanceof IdleStateEvent) {
            String stationId = authenticatedClients.get(channelId);
            if (stationId == null) {
                log.warn("未认证客户端心跳超时, 断开连接, channelId={}", channelId);
                ctx.close();
            } else {
                log.debug("客户端心跳超时, 发送探测, stationId={}", stationId);
                ControlMessageProto.ControlMessage probe = new ControlMessageProto.ControlMessage();
                probe.setMsgType(ControlMessageProto.MsgType.HEARTBEAT_PING);
                probe.setTimestamp(System.currentTimeMillis());
                ctx.writeAndFlush(probe);
            }
        }
    }

    @Override
    public void exceptionCaught(ChannelHandlerContext ctx, Throwable cause) {
        log.error("控制信道异常, channelId={}", channelId, cause);
        ctx.close();
    }

    /** 获取在线客户端数 */
    public static int getOnlineClientCount() {
        return authenticatedClients.size();
    }
}
