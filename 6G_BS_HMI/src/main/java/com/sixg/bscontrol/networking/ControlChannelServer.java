package com.sixg.bscontrol.networking;

import io.netty.bootstrap.ServerBootstrap;
import io.netty.channel.*;
import io.netty.channel.nio.NioEventLoopGroup;
import io.netty.channel.socket.SocketChannel;
import io.netty.channel.socket.nio.NioServerSocketChannel;
import io.netty.handler.codec.LengthFieldBasedFrameDecoder;
import io.netty.handler.codec.LengthFieldPrepender;
import io.netty.handler.codec.protobuf.ProtobufDecoder;
import io.netty.handler.codec.protobuf.ProtobufEncoder;
import io.netty.handler.ssl.SslContext;
import io.netty.handler.ssl.SslContextBuilder;
import io.netty.handler.ssl.SslProvider;
import io.netty.handler.timeout.IdleStateHandler;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.stereotype.Component;

import javax.annotation.PostConstruct;
import javax.annotation.PreDestroy;
import javax.net.ssl.SSLException;
import java.io.File;
import java.util.concurrent.TimeUnit;

/**
 * 控制信道服务器 — 基于 Netty Reactor 线程模型
 * 负责手持终端与基站之间的控制信令通道：
 *   SSL/TLS 握手 → 认证鉴权 → 心跳保活(30s) → 信令编解码(Protobuf) → 业务分发 → 断线自动重连
 */
@Component
public class ControlChannelServer {

    private static final Logger log = LoggerFactory.getLogger(ControlChannelServer.class);

    @Value("${control.channel.port:9090}")
    private int port;

    @Value("${control.channel.ssl.enabled:false}")
    private boolean sslEnabled;

    private EventLoopGroup bossGroup;
    private EventLoopGroup workerGroup;
    private Channel serverChannel;

    @PostConstruct
    public void start() throws Exception {
        bossGroup = new NioEventLoopGroup(1);
        workerGroup = new NioEventLoopGroup();

        ServerBootstrap bootstrap = new ServerBootstrap();
        bootstrap.group(bossGroup, workerGroup)
                .channel(NioServerSocketChannel.class)
                .childHandler(new ChannelInitializer<SocketChannel>() {
                    @Override
                    protected void initChannel(SocketChannel ch) throws SSLException {
                        ChannelPipeline pipeline = ch.pipeline();

                        // SSL/TLS 加密层
                        if (sslEnabled) {
                            File certFile = new File("certs/server.crt");
                            File keyFile = new File("certs/server_pkcs8.key");
                            if (certFile.exists() && keyFile.exists()) {
                                SslContext sslCtx = SslContextBuilder.forServer(certFile, keyFile)
                                        .sslProvider(SslProvider.OPENSSL)
                                        .protocols("TLSv1.3")
                                        .build();
                                pipeline.addLast("ssl", sslCtx.newHandler(ch.alloc()));
                            }
                        }

                        // 帧编解码（2字节长度头 + Protobuf payload）
                        pipeline.addLast("frameDecoder", new LengthFieldBasedFrameDecoder(65536, 0, 2, 0, 2));
                        pipeline.addLast("frameEncoder", new LengthFieldPrepender(2));

                        // Protobuf 编解码
                        pipeline.addLast("protobufDecoder", new ProtobufDecoder(
                                ControlMessageProto.ControlMessage.getDefaultInstance()));
                        pipeline.addLast("protobufEncoder", new ProtobufEncoder());

                        // 心跳保活：30秒读空闲触发心跳检测
                        pipeline.addLast("idleState", new IdleStateHandler(30, 0, 0, TimeUnit.SECONDS));

                        // 业务处理
                        pipeline.addLast("controlHandler", new ControlChannelHandler());
                    }
                })
                .option(ChannelOption.SO_BACKLOG, 128)
                .childOption(ChannelOption.SO_KEEPALIVE, true)
                .childOption(ChannelOption.TCP_NODELAY, true);

        serverChannel = bootstrap.bind(port).sync().channel();
        log.info("控制信道服务器已启动，端口: {}, SSL: {}", port, sslEnabled);
    }

    @PreDestroy
    public void stop() {
        if (serverChannel != null) {
            serverChannel.close();
        }
        if (bossGroup != null) {
            bossGroup.shutdownGracefully();
        }
        if (workerGroup != null) {
            workerGroup.shutdownGracefully();
        }
        log.info("控制信道服务器已关闭");
    }
}
