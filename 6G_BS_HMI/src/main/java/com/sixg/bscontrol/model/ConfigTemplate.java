package com.sixg.bscontrol.model;

import jakarta.persistence.*;
import java.time.LocalDateTime;

/**
 * 配置模板
 */
@Entity
@Table(name = "config_template")
public class ConfigTemplate {

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long id;

    /** 模板名称 */
    private String name;

    /** 适用场景: URBAN/RURAL/HIGHWAY/EMERGENCY */
    private String scenario;

    /** 频段 (GHz) */
    private String frequencyBand;

    /** 发射功率 (dBm) */
    private Integer txPower;

    /** 带宽 (MHz) */
    private Integer bandwidth;

    /** MIMO模式 */
    private String mimoMode;

    /** TDD配比 */
    private String tddRatio;

    /** 网络切片配置 (JSON) */
    @Column(columnDefinition = "TEXT")
    private String sliceConfig;

    /** 创建人 */
    private String createdBy;

    /** 创建时间 */
    private LocalDateTime createTime;

    @PrePersist
    protected void onCreate() {
        createTime = LocalDateTime.now();
    }

    public Long getId() { return id; }
    public void setId(Long id) { this.id = id; }
    public String getName() { return name; }
    public void setName(String name) { this.name = name; }
    public String getScenario() { return scenario; }
    public void setScenario(String scenario) { this.scenario = scenario; }
    public String getFrequencyBand() { return frequencyBand; }
    public void setFrequencyBand(String frequencyBand) { this.frequencyBand = frequencyBand; }
    public Integer getTxPower() { return txPower; }
    public void setTxPower(Integer txPower) { this.txPower = txPower; }
    public Integer getBandwidth() { return bandwidth; }
    public void setBandwidth(Integer bandwidth) { this.bandwidth = bandwidth; }
    public String getMimoMode() { return mimoMode; }
    public void setMimoMode(String mimoMode) { this.mimoMode = mimoMode; }
    public String getTddRatio() { return tddRatio; }
    public void setTddRatio(String tddRatio) { this.tddRatio = tddRatio; }
    public String getSliceConfig() { return sliceConfig; }
    public void setSliceConfig(String sliceConfig) { this.sliceConfig = sliceConfig; }
    public String getCreatedBy() { return createdBy; }
    public void setCreatedBy(String createdBy) { this.createdBy = createdBy; }
    public LocalDateTime getCreateTime() { return createTime; }
}
