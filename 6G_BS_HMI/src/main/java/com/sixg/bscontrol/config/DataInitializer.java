package com.sixg.bscontrol.config;

import com.sixg.bscontrol.service.AlarmService;
import com.sixg.bscontrol.service.BaseStationService;
import com.sixg.bscontrol.service.ConfigTemplateService;
import org.springframework.boot.CommandLineRunner;
import org.springframework.stereotype.Component;

/**
 * 演示数据初始化器
 */
@Component
public class DataInitializer implements CommandLineRunner {

    private final BaseStationService baseStationService;
    private final AlarmService alarmService;
    private final ConfigTemplateService configTemplateService;

    public DataInitializer(BaseStationService baseStationService,
                           AlarmService alarmService,
                           ConfigTemplateService configTemplateService) {
        this.baseStationService = baseStationService;
        this.alarmService = alarmService;
        this.configTemplateService = configTemplateService;
    }

    @Override
    public void run(String... args) {
        baseStationService.initDemoData();
        configTemplateService.initDemoTemplates();

        Long stationId = baseStationService.findAll().get(0).getId();
        alarmService.initDemoAlarms(stationId);
    }
}
