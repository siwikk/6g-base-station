package com.sixg.bscontrol.service;

import com.sixg.bscontrol.model.ConfigTemplate;
import com.sixg.bscontrol.repository.ConfigTemplateRepository;
import org.springframework.stereotype.Service;

import java.util.List;

@Service
public class ConfigTemplateService {

    private final ConfigTemplateRepository repository;

    public ConfigTemplateService(ConfigTemplateRepository repository) {
        this.repository = repository;
    }

    public List<ConfigTemplate> findAll() {
        return repository.findAll();
    }

    public ConfigTemplate save(ConfigTemplate template) {
        return repository.save(template);
    }

    public void deleteById(Long id) {
        repository.deleteById(id);
    }

    public void initDemoTemplates() {
        if (repository.count() > 0) return;

        ConfigTemplate t1 = new ConfigTemplate();
        t1.setName("城市密集覆盖");
        t1.setScenario("URBAN");
        t1.setFrequencyBand("7.125");
        t1.setTxPower(37);
        t1.setBandwidth(400);
        t1.setMimoMode("64x64 MIMO");
        t1.setTddRatio("7:3");
        t1.setSliceConfig("{\"eMBB\":true,\"uRLLC\":false,\"mMTC\":true}");
        t1.setCreatedBy("admin");
        repository.save(t1);

        ConfigTemplate t2 = new ConfigTemplate();
        t2.setName("高速公路覆盖");
        t2.setScenario("HIGHWAY");
        t2.setFrequencyBand("7.125");
        t2.setTxPower(43);
        t2.setBandwidth(200);
        t2.setMimoMode("32x32 MIMO");
        t2.setTddRatio("8:2");
        t2.setSliceConfig("{\"eMBB\":true,\"uRLLC\":true,\"mMTC\":false}");
        t2.setCreatedBy("admin");
        repository.save(t2);

        ConfigTemplate t3 = new ConfigTemplate();
        t3.setName("应急通信保障");
        t3.setScenario("EMERGENCY");
        t3.setFrequencyBand("7.125");
        t3.setTxPower(46);
        t3.setBandwidth(100);
        t3.setMimoMode("16x16 MIMO");
        t3.setTddRatio("5:5");
        t3.setSliceConfig("{\"eMBB\":false,\"uRLLC\":true,\"mMTC\":true}");
        t3.setCreatedBy("admin");
        repository.save(t3);
    }
}
