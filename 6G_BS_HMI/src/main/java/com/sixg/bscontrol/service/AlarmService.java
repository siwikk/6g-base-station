package com.sixg.bscontrol.service;

import com.sixg.bscontrol.model.AlarmRecord;
import com.sixg.bscontrol.repository.AlarmRecordRepository;
import org.springframework.stereotype.Service;

import java.time.LocalDateTime;
import java.util.List;
import java.util.Random;

@Service
public class AlarmService {

    private final AlarmRecordRepository repository;
    private final Random random = new Random();

    private static final String[] LEVELS = {"INFO", "WARNING", "CRITICAL"};
    private static final String[] TYPES = {"射频异常", "电源异常", "温度过高", "连接丢失", "信号衰减", "天线故障", "GPS漂移"};
    private static final String[] MESSAGES = {
            "射频功率输出异常，请检查功放模块",
            "电源电压波动，切换至备用电源",
            "设备温度超过告警阈值(65°C)",
            "与核心网连接中断，正在尝试重连",
            "下行信号强度衰减超过10dB",
            "天线方位角电机反馈异常",
            "GPS定位数据漂移超出范围"
    };

    public AlarmService(AlarmRecordRepository repository) {
        this.repository = repository;
    }

    public List<AlarmRecord> findAll() {
        return repository.findAllByOrderByAlarmTimeDesc();
    }

    public List<AlarmRecord> getUnacknowledged() {
        return repository.findByAcknowledgedOrderByAlarmTimeDesc(false);
    }

    public long getUnacknowledgedCount() {
        return repository.countByAcknowledged(false);
    }

    public AlarmRecord acknowledge(Long id, String user) {
        AlarmRecord alarm = repository.findById(id).orElse(null);
        if (alarm != null && !alarm.getAcknowledged()) {
            alarm.setAcknowledged(true);
            alarm.setAcknowledgedBy(user);
            alarm.setAcknowledgeTime(LocalDateTime.now());
            return repository.save(alarm);
        }
        return alarm;
    }

    /** 生成随机告警 */
    public AlarmRecord generateRandomAlarm(Long stationId) {
        int idx = random.nextInt(TYPES.length);
        AlarmRecord alarm = new AlarmRecord();
        alarm.setStationId(stationId);
        alarm.setLevel(LEVELS[random.nextInt(3)]);
        alarm.setType(TYPES[idx]);
        alarm.setMessage(MESSAGES[idx]);
        return repository.save(alarm);
    }

    /** 初始化演示告警 */
    public void initDemoAlarms(Long stationId) {
        if (repository.count() > 0) return;
        generateRandomAlarm(stationId);
        generateRandomAlarm(stationId);
        generateRandomAlarm(stationId);
    }
}
