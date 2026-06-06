package com.sixg.bscontrol.config;

import com.sixg.bscontrol.websocket.DataWebSocketHandler;
import org.springframework.context.annotation.Bean;
import org.springframework.context.annotation.Configuration;
import org.springframework.web.socket.config.annotation.EnableWebSocket;
import org.springframework.web.socket.config.annotation.WebSocketConfigurer;
import org.springframework.web.socket.config.annotation.WebSocketHandlerRegistry;

@Configuration
@EnableWebSocket
public class WebSocketConfig implements WebSocketConfigurer {

    @Override
    public void registerWebSocketHandlers(WebSocketHandlerRegistry registry) {
        registry.addHandler(dataWebSocketHandler(), "/ws/data")
                .setAllowedOrigins("*");
    }

    @Bean
    public DataWebSocketHandler dataWebSocketHandler() {
        return new DataWebSocketHandler();
    }
}
