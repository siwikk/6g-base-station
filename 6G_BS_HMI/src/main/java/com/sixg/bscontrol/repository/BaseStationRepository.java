package com.sixg.bscontrol.repository;

import com.sixg.bscontrol.model.BaseStation;
import org.springframework.data.jpa.repository.JpaRepository;
import org.springframework.stereotype.Repository;

import java.util.List;

@Repository
public interface BaseStationRepository extends JpaRepository<BaseStation, Long> {
    List<BaseStation> findByStatus(String status);
}
