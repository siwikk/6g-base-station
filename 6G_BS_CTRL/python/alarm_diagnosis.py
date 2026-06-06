"""
手持6G通讯车载移动基站机器控制系统
告警与故障诊断模块 (Python)

功能:
  - 规则引擎: 基于阈值规则匹配告警
  - 异常检测: 基于3σ统计的简单ML预测
  - 告警分级: INFO / WARNING / CRITICAL
"""

import json
import time
import math
import random
from collections import deque
from dataclasses import dataclass
from typing import Optional


# ============ 数据模型 ============

@dataclass
class SensorData:
    """传感器数据"""
    rf_power_dbm: float          # 射频功率
    rf_temp_c: float             # 功放温度
    vswr: float                  # 驻波比
    battery_soc: float           # 电池电量
    voltage_v: float             # 电压
    current_a: float             # 电流
    cpu_usage: float             # CPU使用率
    memory_usage: float          # 内存使用率
    vibration_rms: float         # 振动RMS
    timestamp: float             # 时间戳


@dataclass
class AlarmEvent:
    """告警事件"""
    level: str                   # INFO / WARNING / CRITICAL
    module: str                  # 模块名称
    alarm_type: str              # 告警类型
    message: str                 # 告警消息
    value: float                 # 触发值
    threshold: float             # 阈值
    timestamp: float             # 时间戳


# ============ 规则引擎 ============

class RuleEngine:
    """
    基于阈值的规则引擎
    定义告警规则，匹配传感器数据
    """

    def __init__(self):
        self.rules = [
            # (模块, 类型, 字段名, 阈值, 等级, 消息模板)
            ("RF", "RF_POWER_ABNORMAL", "rf_power_dbm", (20, 46), "WARNING",
             "射频功率异常: {value:.1f} dBm (正常范围 {low}-{high} dBm)"),
            ("RF", "RF_OVERHEAT", "rf_temp_c", (65, 80), "CRITICAL",
             "功放温度过高: {value:.1f}°C (告警>{low}°C, 严重>{high}°C)"),
            ("RF", "RF_VSWR_HIGH", "vswr", (2.0, 3.0), "WARNING",
             "驻波比过高: {value:.2f} (告警>{low}, 严重>{high})"),
            ("POWER", "BATTERY_LOW", "battery_soc", (30, 15), "WARNING",
             "电池电量低: {value:.0f}% (警告<{low}%, 严重<{high}%)"),
            ("POWER", "POWER_VOLTAGE_ABNORMAL", "voltage_v", (42, 58), "WARNING",
             "电压异常: {value:.1f}V (正常 {low}-{high}V)"),
            ("POWER", "POWER_OVERCURRENT", "current_a", (20, 30), "WARNING",
             "电流过大: {value:.1f}A (告警>{low}A, 严重>{high}A)"),
            ("SYSTEM", "CPU_HIGH", "cpu_usage", (80, 95), "WARNING",
             "CPU使用率过高: {value:.1f}% (警告>{low}%, 严重>{high}%)"),
            ("SYSTEM", "MEMORY_HIGH", "memory_usage", (85, 95), "INFO",
             "内存使用率过高: {value:.1f}% (警告>{low}%, 严重>{high}%)"),
            ("SENSOR", "VIBRATION_ABNORMAL", "vibration_rms", (3.0, 5.0), "WARNING",
             "振动异常: {value:.2f}g (告警>{low}g, 严重>{high}g)"),
        ]

    def evaluate(self, data: SensorData) -> list[AlarmEvent]:
        """
        对传感器数据逐条匹配规则
        返回触发的告警列表
        """
        alarms = []

        for module, alarm_type, field, thresholds, level, template in self.rules:
            value = getattr(data, field, None)
            if value is None:
                continue

            warn_threshold, crit_threshold = thresholds
            alarm_level = None

            # 判断告警级别
            if isinstance(warn_threshold, (int, float)):
                # 上限告警 (value > threshold)
                if value >= crit_threshold:
                    alarm_level = "CRITICAL"
                elif value >= warn_threshold:
                    alarm_level = level
            else:
                # 范围告警 (value 超出范围)
                low, high = warn_threshold, crit_threshold
                if value < low or value > high:
                    alarm_level = level

            if alarm_level:
                msg = template.format(
                    value=value,
                    low=warn_threshold,
                    high=crit_threshold
                )
                alarms.append(AlarmEvent(
                    level=alarm_level,
                    module=module,
                    alarm_type=alarm_type,
                    message=msg,
                    value=value,
                    threshold=warn_threshold if isinstance(warn_threshold, (int, float)) else 0,
                    timestamp=data.timestamp
                ))

        return alarms


# ============ 3σ异常检测 ============

class AnomalyDetector:
    """
    基于3σ原则的异常检测
    维护一个滑动窗口的历史数据，当新值超出 mean ± 3*std 时告警
    """

    def __init__(self, window_size: int = 100):
        self.window_size = window_size
        self.history: dict[str, deque] = {}

    def _get_history(self, key: str) -> deque:
        if key not in self.history:
            self.history[key] = deque(maxlen=self.window_size)
        return self.history[key]

    def detect(self, data: SensorData) -> list[AlarmEvent]:
        """
        检测异常值
        对关键指标做3σ检测
        """
        alarms = []
        fields = ["rf_power_dbm", "rf_temp_c", "vswr", "voltage_v", "current_a"]

        for field in fields:
            value = getattr(data, field, None)
            if value is None:
                continue

            hist = self._get_history(field)
            hist.append(value)

            if len(hist) < 10:  # 数据太少，不检测
                continue

            # 计算均值和标准差
            mean = sum(hist) / len(hist)
            variance = sum((x - mean) ** 2 for x in hist) / len(hist)
            std = math.sqrt(variance)

            # 3σ检测
            if abs(value - mean) > 3 * std:
                alarms.append(AlarmEvent(
                    level="WARNING",
                    module="ANOMALY",
                    alarm_type=f"{field.upper()}_ANOMALY",
                    message=f"{field} 异常波动: {value:.2f} (均值={mean:.2f}, 3σ={3*std:.2f})",
                    value=value,
                    threshold=float(mean + 3 * std),
                    timestamp=data.timestamp
                ))

        return alarms


# ============ 告警聚合器 ============

class AlarmAggregator:
    """
    告警聚合
    - 相同类型告警在短时间内只上报一次
    - 低级别告警被高级别覆盖
    """

    def __init__(self, cooldown_seconds: float = 10.0):
        self.cooldown = cooldown_seconds
        self.last_alarm_time: dict[str, float] = {}

    def filter(self, alarms: list[AlarmEvent]) -> list[AlarmEvent]:
        """过滤重复告警"""
        result = []
        now = time.time()

        for alarm in alarms:
            key = f"{alarm.module}_{alarm.alarm_type}"

            if key in self.last_alarm_time:
                elapsed = now - self.last_alarm_time[key]
                if elapsed < self.cooldown:
                    continue  # 冷却期内，忽略

            self.last_alarm_time[key] = now
            result.append(alarm)

        return result


# ============ 主诊断引擎 ============

class DiagnosisEngine:
    """
    告警诊断引擎
    整合规则引擎 + 异常检测 + 聚合
    """

    def __init__(self):
        self.rule_engine = RuleEngine()
        self.anomaly_detector = AnomalyDetector(window_size=50)
        self.aggregator = AlarmAggregator(cooldown_seconds=5.0)
        self.alarm_history: list[AlarmEvent] = []

    def analyze(self, data: SensorData) -> list[AlarmEvent]:
        """
        分析传感器数据，返回新产生的告警
        """
        alarms = []

        # 规则引擎匹配
        alarms.extend(self.rule_engine.evaluate(data))

        # 异常检测
        alarms.extend(self.anomaly_detector.detect(data))

        # 去重聚合
        alarms = self.aggregator.filter(alarms)

        # 记录历史
        self.alarm_history.extend(alarms)

        return alarms

    def get_alarm_stats(self) -> dict:
        """获取告警统计"""
        total = len(self.alarm_history)
        critical = sum(1 for a in self.alarm_history if a.level == "CRITICAL")
        warning = sum(1 for a in self.alarm_history if a.level == "WARNING")
        info = sum(1 for a in self.alarm_history if a.level == "INFO")
        return {
            "total": total,
            "critical": critical,
            "warning": warning,
            "info": info
        }


# ============ 演示入口 ============

def simulate_sensor_data() -> SensorData:
    """模拟传感器数据"""
    return SensorData(
        rf_power_dbm=35.0 + random.uniform(-5, 5),
        rf_temp_c=45.0 + random.uniform(-10, 30),    # 偶尔触发过热
        vswr=1.2 + random.uniform(0, 2.5),            # 偶尔驻波比高
        battery_soc=random.uniform(10, 100),           # 偶尔低电量
        voltage_v=48.0 + random.uniform(-8, 3),        # 偶尔电压异常
        current_a=5.0 + random.uniform(0, 25),         # 偶尔过流
        cpu_usage=50.0 + random.uniform(0, 50),
        memory_usage=60.0 + random.uniform(0, 30),
        vibration_rms=1.0 + random.uniform(0, 5),
        timestamp=time.time()
    )


def main():
    print("=" * 50)
    print(" 告警与故障诊断模块 - 演示")
    print("=" * 50)

    engine = DiagnosisEngine()

    for i in range(20):
        data = simulate_sensor_data()
        alarms = engine.analyze(data)

        if alarms:
            for alarm in alarms:
                print(f"\n[ALARM][{alarm.level}][{alarm.module}] {alarm.message}")

        if (i + 1) % 5 == 0:
            stats = engine.get_alarm_stats()
            print(f"\n--- 告警统计 (第{i+1}轮) ---")
            print(f"  总计: {stats['total']}, "
                  f"CRITICAL: {stats['critical']}, "
                  f"WARNING: {stats['warning']}, "
                  f"INFO: {stats['info']}")

        time.sleep(0.5)

    print("\n" + "=" * 50)
    print(" 演示结束")
    print("=" * 50)


if __name__ == "__main__":
    main()
