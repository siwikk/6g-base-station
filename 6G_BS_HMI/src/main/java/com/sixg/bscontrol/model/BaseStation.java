package com.sixg.bscontrol.model;

import jakarta.persistence.*;
import java.time.LocalDateTime;

/**
 * 基站实体
 */
@Entity
@Table(name = "base_station")
public class BaseStation {

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long id;

    /** 基站名称 */
    private String name;

    /** 基站状态: ONLINE/OFFLINE/STANDBY/ALARM */
    private String status;

    /** 6G频段 (GHz) */
    private String frequencyBand;

    /** 发射功率 (dBm) */
    private Integer txPower;

    /** 带宽 (MHz) */
    private Integer bandwidth;

    /** MIMO模式 */
    private String mimoMode;

    /** 信号强度 (dBm) */
    private Integer signalStrength;

    /** 连接用户数 */
    private Integer connectedUsers;

    /** 上行流量 (Mbps) */
    private Double uplinkTraffic;

    /** 下行流量 (Mbps) */
    private Double downlinkTraffic;

    /** CPU使用率 (%) */
    private Double cpuUsage;

    /** 内存使用率 (%) */
    private Double memoryUsage;

    /** 设备温度 (°C) */
    private Double temperature;

    /** 经纬度 */
    private Double latitude;
    private Double longitude;

    /** 车辆速度 (km/h) */
    private Double vehicleSpeed;

    /** 电源状态 */
    private String powerSource; // BATTERY/GENERATOR/MAINS

    /** 电量 (%) */
    private Integer batteryLevel;

    /** 最后在线时间 */
    private LocalDateTime lastOnlineTime;

    /** 创建时间 */
    private LocalDateTime createTime;

    /** 更新时间 */
    private LocalDateTime updateTime;

    @PrePersist
    protected void onCreate() {
        createTime = LocalDateTime.now();
        updateTime = LocalDateTime.now();
        if (status == null) status = "STANDBY";
    }

    @PreUpdate
    protected void onUpdate() {
        updateTime = LocalDateTime.now();
    }

    // Getters & Setters
    public Long getId() { return id; }
    public void setId(Long id) { this.id = id; }
    public String getName() { return name; }
    public void setName(String name) { this.name = name; }
    public String getStatus() { return status; }
    public void setStatus(String status) { this.status = status; }
    public String getFrequencyBand() { return frequencyBand; }
    public void setFrequencyBand(String frequencyBand) { this.frequencyBand = frequencyBand; }
    public Integer getTxPower() { return txPower; }
    public void setTxPower(Integer txPower) { this.txPower = txPower; }
    public Integer getBandwidth() { return bandwidth; }
    public void setBandwidth(Integer bandwidth) { this.bandwidth = bandwidth; }
    public String getMimoMode() { return mimoMode; }
    public void setMimoMode(String mimoMode) { this.mimoMode = mimoMode; }
    public Integer getSignalStrength() { return signalStrength; }
    public void setSignalStrength(Integer signalStrength) { this.signalStrength = signalStrength; }
    public Integer getConnectedUsers() { return connectedUsers; }
    public void setConnectedUsers(Integer connectedUsers) { this.connectedUsers = connectedUsers; }
    public Double getUplinkTraffic() { return uplinkTraffic; }
    public void setUplinkTraffic(Double uplinkTraffic) { this.uplinkTraffic = uplinkTraffic; }
    public Double getDownlinkTraffic() { return downlinkTraffic; }
    public void setDownlinkTraffic(Double downlinkTraffic) { this.downlinkTraffic = downlinkTraffic; }
    public Double getCpuUsage() { return cpuUsage; }
    public void setCpuUsage(Double cpuUsage) { this.cpuUsage = cpuUsage; }
    public Double getMemoryUsage() { return memoryUsage; }
    public void setMemoryUsage(Double memoryUsage) { this.memoryUsage = memoryUsage; }
    public Double getTemperature() { return temperature; }
    public void setTemperature(Double temperature) { this.temperature = temperature; }
    public Double getLatitude() { return latitude; }
    public void setLatitude(Double latitude) { this.latitude = latitude; }
    public Double getLongitude() { return longitude; }
    public void setLongitude(Double longitude) { this.longitude = longitude; }
    public Double getVehicleSpeed() { return vehicleSpeed; }
    public void setVehicleSpeed(Double vehicleSpeed) { this.vehicleSpeed = vehicleSpeed; }
    public String getPowerSource() { return powerSource; }
    public void setPowerSource(String powerSource) { this.powerSource = powerSource; }
    public Integer getBatteryLevel() { return batteryLevel; }
    public void setBatteryLevel(Integer batteryLevel) { this.batteryLevel = batteryLevel; }
    public LocalDateTime getLastOnlineTime() { return lastOnlineTime; }
    public void setLastOnlineTime(LocalDateTime lastOnlineTime) { this.lastOnlineTime = lastOnlineTime; }
    public LocalDateTime getCreateTime() { return createTime; }
    public LocalDateTime getUpdateTime() { return updateTime; }
}
