package com.sixg.bscontrol.service;

import com.sixg.bscontrol.model.BaseStation;
import com.sixg.bscontrol.repository.BaseStationRepository;
import org.springframework.stereotype.Service;

import java.time.LocalDateTime;
import java.util.List;
import java.util.Optional;
import java.util.Random;

@Service
public class BaseStationService {

    private final BaseStationRepository repository;
    private final Random random = new Random();

    public BaseStationService(BaseStationRepository repository) {
        this.repository = repository;
    }

    public List<BaseStation> findAll() {
        return repository.findAll();
    }

    public Optional<BaseStation> findById(Long id) {
        return repository.findById(id);
    }

    public BaseStation save(BaseStation station) {
        return repository.save(station);
    }

    public void deleteById(Long id) {
        repository.deleteById(id);
    }

    /** 模拟基站实时数据刷新 */
    public BaseStation simulateData(Long id) {
        BaseStation bs = repository.findById(id).orElse(null);
        if (bs == null) return null;

        bs.setSignalStrength(-60 + random.nextInt(30));
        bs.setConnectedUsers(5 + random.nextInt(50));
        bs.setUplinkTraffic(Math.round(random.nextDouble() * 200 * 100.0) / 100.0);
        bs.setDownlinkTraffic(Math.round(random.nextDouble() * 800 * 100.0) / 100.0);
        bs.setCpuUsage(Math.round(random.nextDouble() * 60 * 100.0) / 100.0 + 20);
        bs.setMemoryUsage(Math.round(random.nextDouble() * 40 * 100.0) / 100.0 + 30);
        bs.setTemperature(Math.round(random.nextDouble() * 20 * 100.0) / 100.0 + 35);
        bs.setVehicleSpeed(Math.round(random.nextDouble() * 60 * 100.0) / 100.0d);
        bs.setLastOnlineTime(LocalDateTime.now());
        return repository.save(bs);
    }

    /** 初始化演示数据 */
    public void initDemoData() {
        if (repository.count() > 0) return;

        BaseStation bs = new BaseStation();
        bs.setName("6G车载基站-01");
        bs.setStatus("ONLINE");
        bs.setFrequencyBand("7.125");
        bs.setTxPower(43);
        bs.setBandwidth(400);
        bs.setMimoMode("64x64 MIMO");
        bs.setSignalStrength(-52);
        bs.setConnectedUsers(23);
        bs.setUplinkTraffic(45.6);
        bs.setDownlinkTraffic(312.8);
        bs.setCpuUsage(45.2);
        bs.setMemoryUsage(52.8);
        bs.setTemperature(42.5);
        bs.setLatitude(39.9042);
        bs.setLongitude(116.4074);
        bs.setVehicleSpeed(0.0);
        bs.setPowerSource("GENERATOR");
        bs.setBatteryLevel(85);
        bs.setLastOnlineTime(LocalDateTime.now());
        repository.save(bs);
    }
}
