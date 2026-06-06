package com.sixg.bscontrol.model;

import jakarta.persistence.*;
import java.time.LocalDateTime;

/**
 * 操作日志
 */
@Entity
@Table(name = "operation_log")
public class OperationLog {

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long id;

    /** 操作人 */
    private String operator;

    /** 操作类型 */
    private String action;

    /** 操作目标 */
    private String target;

    /** 操作详情 */
    private String detail;

    /** 操作结果: SUCCESS/FAILED */
    private String result;

    /** 操作时间 */
    private LocalDateTime operationTime;

    @PrePersist
    protected void onCreate() {
        operationTime = LocalDateTime.now();
    }

    public Long getId() { return id; }
    public void setId(Long id) { this.id = id; }
    public String getOperator() { return operator; }
    public void setOperator(String operator) { this.operator = operator; }
    public String getAction() { return action; }
    public void setAction(String action) { this.action = action; }
    public String getTarget() { return target; }
    public void setTarget(String target) { this.target = target; }
    public String getDetail() { return detail; }
    public void setDetail(String detail) { this.detail = detail; }
    public String getResult() { return result; }
    public void setResult(String result) { this.result = result; }
    public LocalDateTime getOperationTime() { return operationTime; }
}
