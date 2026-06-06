package com.sixg.bscontrol.model;

import jakarta.persistence.*;
import java.time.LocalDateTime;

/**
 * 告警记录
 */
@Entity
@Table(name = "alarm_record")
public class AlarmRecord {

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long id;

    /** 关联基站ID */
    private Long stationId;

    /** 告警等级: INFO/WARNING/CRITICAL */
    private String level;

    /** 告警类型 */
    private String type;

    /** 告警消息 */
    private String message;

    /** 是否已确认 */
    private Boolean acknowledged;

    /** 确认人 */
    private String acknowledgedBy;

    /** 告警时间 */
    private LocalDateTime alarmTime;

    /** 确认时间 */
    private LocalDateTime acknowledgeTime;

    @PrePersist
    protected void onCreate() {
        alarmTime = LocalDateTime.now();
        acknowledged = false;
    }

    public Long getId() { return id; }
    public void setId(Long id) { this.id = id; }
    public Long getStationId() { return stationId; }
    public void setStationId(Long stationId) { this.stationId = stationId; }
    public String getLevel() { return level; }
    public void setLevel(String level) { this.level = level; }
    public String getType() { return type; }
    public void setType(String type) { this.type = type; }
    public String getMessage() { return message; }
    public void setMessage(String message) { this.message = message; }
    public Boolean getAcknowledged() { return acknowledged; }
    public void setAcknowledged(Boolean acknowledged) { this.acknowledged = acknowledged; }
    public String getAcknowledgedBy() { return acknowledgedBy; }
    public void setAcknowledgedBy(String acknowledgedBy) { this.acknowledgedBy = acknowledgedBy; }
    public LocalDateTime getAlarmTime() { return alarmTime; }
    public LocalDateTime getAcknowledgeTime() { return acknowledgeTime; }
    public void setAcknowledgeTime(LocalDateTime acknowledgeTime) { this.acknowledgeTime = acknowledgeTime; }
}
