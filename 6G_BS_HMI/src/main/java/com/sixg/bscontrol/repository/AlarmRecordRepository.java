package com.sixg.bscontrol.repository;

import com.sixg.bscontrol.model.AlarmRecord;
import org.springframework.data.jpa.repository.JpaRepository;
import org.springframework.stereotype.Repository;

import java.util.List;

@Repository
public interface AlarmRecordRepository extends JpaRepository<AlarmRecord, Long> {
    List<AlarmRecord> findByStationIdOrderByAlarmTimeDesc(Long stationId);
    List<AlarmRecord> findByAcknowledgedOrderByAlarmTimeDesc(Boolean acknowledged);
    List<AlarmRecord> findAllByOrderByAlarmTimeDesc();
    long countByAcknowledged(Boolean acknowledged);
}
