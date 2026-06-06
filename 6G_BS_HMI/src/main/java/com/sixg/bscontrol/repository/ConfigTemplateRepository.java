package com.sixg.bscontrol.repository;

import com.sixg.bscontrol.model.ConfigTemplate;
import org.springframework.data.jpa.repository.JpaRepository;
import org.springframework.stereotype.Repository;

@Repository
public interface ConfigTemplateRepository extends JpaRepository<ConfigTemplate, Long> {
}
