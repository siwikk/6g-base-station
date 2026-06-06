package com.sixg.bscontrol;

import org.springframework.boot.SpringApplication;
import org.springframework.boot.autoconfigure.SpringBootApplication;
import org.springframework.scheduling.annotation.EnableScheduling;

@SpringBootApplication
@EnableScheduling
public class HmiApplication {
    public static void main(String[] args) {
        SpringApplication.run(HmiApplication.class, args);
    }
}
