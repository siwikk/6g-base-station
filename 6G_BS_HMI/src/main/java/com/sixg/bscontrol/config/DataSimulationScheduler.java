package com.sixg.bscontrol.config;

import com.sixg.bscontrol.model.AlarmRecord;
import com.sixg.bscontrol.model.BaseStation;
import com.sixg.bscontrol.service.AlarmService;
import com.sixg.bscontrol.service.BaseStationService;
import com.sixg.bscontrol.websocket.DataWebSocketHandler;
import org.springframework.scheduling.annotation.Scheduled;
import org.springframework.stereotype.Component;

import java.util.*;

/**
 * 定时数据模拟任务 (每3秒刷新一次实时数据)
 */
@Component
public class DataSimulationScheduler {

    private final BaseStationService baseStationService;
    private final AlarmService alarmService;
    private final DataWebSocketHandler webSocketHandler;
    private final Random random = new Random();
    private int tick = 0;

    public DataSimulationScheduler(BaseStationService baseStationService,
                                   AlarmService alarmService,
                                   DataWebSocketHandler webSocketHandler) {
        this.baseStationService = baseStationService;
        this.alarmService = alarmService;
        this.webSocketHandler = webSocketHandler;
    }

    @Scheduled(fixedRate = 3000)
    public void simulateData() {
        List<BaseStation> stations = baseStationService.findAll();
        if (stations.isEmpty()) return;

        tick++;

        // 刷新基站数据
        for (BaseStation station : stations) {
            baseStationService.simulateData(station.getId());
        }

        // 每15秒随机生成一个告警
        if (tick % 5 == 0 && random.nextInt(3) == 0) {
            Long stationId = stations.get(random.nextInt(stations.size())).getId();
            AlarmRecord alarm = alarmService.generateRandomAlarm(stationId);
        }

        // 构建推送数据
        List<BaseStation> refreshedStations = baseStationService.findAll();
        Map<String, Object> data = new HashMap<>();
        data.put("type", "station_data");
        data.put("stations", refreshedStations);
        data.put("unacknowledgedAlarms", alarmService.getUnacknowledgedCount());
        data.put("timestamp", System.currentTimeMillis());

        // 通过WebSocket广播
        webSocketHandler.broadcastStationData(data);
    }
}
