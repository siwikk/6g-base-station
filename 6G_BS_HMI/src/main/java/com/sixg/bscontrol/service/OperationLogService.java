package com.sixg.bscontrol.service;

import com.sixg.bscontrol.model.OperationLog;
import com.sixg.bscontrol.repository.OperationLogRepository;
import org.springframework.stereotype.Service;

import java.util.List;

@Service
public class OperationLogService {

    private final OperationLogRepository repository;

    public OperationLogService(OperationLogRepository repository) {
        this.repository = repository;
    }

    public List<OperationLog> findAll() {
        return repository.findAllByOrderByOperationTimeDesc();
    }

    public void log(String operator, String action, String target, String detail, String result) {
        OperationLog log = new OperationLog();
        log.setOperator(operator);
        log.setAction(action);
        log.setTarget(target);
        log.setDetail(detail);
        log.setResult(result);
        repository.save(log);
    }
}
