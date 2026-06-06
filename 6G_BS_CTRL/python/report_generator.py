#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
6G基站报表生成器 — 运行日报/周报、覆盖分析、故障统计

算法：数据聚合(groupby)、时间序列重采样、统计图表生成

流程：从数据库/API拉取数据 → Pandas加载为DataFrame →
       按时间/基站分组聚合 → 计算统计指标(均值/峰值/95分位) →
       Matplotlib生成图表 → 导出为PDF/HTML报表

依赖: pip install pandas matplotlib numpy
"""

import os
import sys
import json
import datetime
from collections import defaultdict
from typing import Dict, List, Any, Optional

try:
    import pandas as pd
    import numpy as np
    import matplotlib
    matplotlib.use('Agg')  # 无GUI后端
    import matplotlib.pyplot as plt
    import matplotlib.dates as mdates
    HAS_PLOT_LIBS = True
except ImportError:
    HAS_PLOT_LIBS = False
    print("[WARN] matplotlib/pandas 未安装, 图表功能将受限")


class ReportGenerator:
    """6G基站报表生成器"""

    # 中文字体设置
    plt.rcParams['font.sans-serif'] = ['SimHei', 'Microsoft YaHei', 'DejaVu Sans']
    plt.rcParams['axes.unicode_minus'] = False

    def __init__(self, data_source: str = "api", api_url: str = "http://localhost:8080"):
        self.data_source = data_source
        self.api_url = api_url
        self.df: Optional[pd.DataFrame] = None

    # ========== 数据获取 ==========

    def fetch_data_from_api(self, start_time: str, end_time: str) -> pd.DataFrame:
        """从API获取基站数据"""
        # 模拟数据 (生产环境替换为实际API调用)
        np.random.seed(42)
        hours = pd.date_range(start=start_time, end=end_time, freq='5min')
        n = len(hours)

        data = {
            'timestamp': hours,
            'station_id': ['BS-6G-001'] * n,
            'signal_strength_dbm': np.random.normal(-48, 5, n),
            'connected_users': np.random.poisson(120, n),
            'uplink_traffic_mbps': np.random.normal(450, 80, n),
            'downlink_traffic_mbps': np.random.normal(1200, 200, n),
            'cpu_usage_pct': np.random.normal(38, 8, n),
            'memory_usage_pct': np.random.normal(55, 10, n),
            'temperature_c': np.random.normal(42, 3, n),
            'power_consumption_w': np.random.normal(290, 30, n),
            'packet_loss_rate': np.abs(np.random.normal(0.002, 0.003, n)),
            'latency_ms': np.random.normal(8, 3, n),
            'alarm_count': np.random.poisson(0.5, n),
        }
        return pd.DataFrame(data)

    def load_data(self, start_time: str, end_time: str):
        """加载数据"""
        self.df = self.fetch_data_from_api(start_time, end_time)
        self.df['timestamp'] = pd.to_datetime(self.df['timestamp'])
        self.df.set_index('timestamp', inplace=True)
        print(f"[Report] 数据加载完成: {len(self.df)} 条记录")

    # ========== 统计计算 ==========

    def compute_statistics(self, df: pd.DataFrame) -> Dict[str, Any]:
        """计算关键统计指标"""
        stats = {}

        numeric_cols = df.select_dtypes(include=[np.number]).columns.tolist()

        for col in numeric_cols:
            stats[col] = {
                'mean':   round(float(df[col].mean()), 2),
                'median': round(float(df[col].median()), 2),
                'max':    round(float(df[col].max()), 2),
                'min':    round(float(df[col].min()), 2),
                'p95':    round(float(df[col].quantile(0.95)), 2),
                'p99':    round(float(df[col].quantile(0.99)), 2),
                'std':    round(float(df[col].std()), 2),
            }

        return stats

    def compute_hourly_aggregates(self, df: pd.DataFrame) -> pd.DataFrame:
        """按小时聚合"""
        return df.resample('1h').agg({
            'signal_strength_dbm': 'mean',
            'connected_users': 'max',
            'downlink_traffic_mbps': 'sum',
            'uplink_traffic_mbps': 'sum',
            'cpu_usage_pct': 'mean',
            'temperature_c': 'max',
            'alarm_count': 'sum',
        })

    def compute_daily_summary(self, df: pd.DataFrame) -> Dict[str, Any]:
        """日报摘要"""
        hourly = self.compute_hourly_aggregates(df)
        return {
            'total_traffic_gb': round(float(hourly['downlink_traffic_mbps'].sum() / 1024), 2),
            'peak_users': int(hourly['connected_users'].max()),
            'avg_users': round(float(hourly['connected_users'].mean()), 1),
            'max_temp_c': round(float(hourly['temperature_c'].max()), 1),
            'total_alarms': int(hourly['alarm_count'].sum()),
            'avg_signal_dbm': round(float(hourly['signal_strength_dbm'].mean()), 1),
            'availability_pct': round(float(len(df[df['connected_users'] > 0]) / len(df) * 100), 2),
        }

    # ========== 图表生成 ==========

    def plot_signal_strength(self, df: pd.DataFrame, output_path: str):
        """信号强度时序图"""
        fig, ax = plt.subplots(figsize=(12, 5))
        hourly = df['signal_strength_dbm'].resample('10min').mean()

        ax.plot(hourly.index, hourly.values, color='#00c8ff', linewidth=1.2, label='信号强度')
        ax.axhline(y=-60, color='red', linestyle='--', alpha=0.7, label='告警阈值 (-60dBm)')
        ax.fill_between(hourly.index, hourly.values, -90, alpha=0.1, color='#00c8ff')
        ax.set_ylabel('信号强度 (dBm)', fontsize=11)
        ax.set_title('6G基站信号强度趋势', fontsize=14, fontweight='bold')
        ax.legend(loc='upper right')
        ax.grid(True, alpha=0.3)
        ax.xaxis.set_major_formatter(mdates.DateFormatter('%m/%d %H:%M'))
        fig.tight_layout()
        fig.savefig(output_path, dpi=150)
        plt.close(fig)
        print(f"[Report] 信号强度图已保存: {output_path}")

    def plot_traffic(self, df: pd.DataFrame, output_path: str):
        """流量图"""
        fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(12, 8), sharex=True)

        hourly = df.resample('10min').agg({
            'downlink_traffic_mbps': 'mean',
            'uplink_traffic_mbps': 'mean',
        })

        ax1.fill_between(hourly.index, hourly['downlink_traffic_mbps'], alpha=0.3, color='#00c8ff')
        ax1.plot(hourly.index, hourly['downlink_traffic_mbps'], color='#00c8ff', linewidth=1.2)
        ax1.set_ylabel('下行流量 (Mbps)', fontsize=11)
        ax1.set_title('6G基站流量趋势', fontsize=14, fontweight='bold')
        ax1.grid(True, alpha=0.3)

        ax2.fill_between(hourly.index, hourly['uplink_traffic_mbps'], alpha=0.3, color='#00ff88')
        ax2.plot(hourly.index, hourly['uplink_traffic_mbps'], color='#00ff88', linewidth=1.2)
        ax2.set_ylabel('上行流量 (Mbps)', fontsize=11)
        ax2.grid(True, alpha=0.3)
        ax2.xaxis.set_major_formatter(mdates.DateFormatter('%m/%d %H:%M'))

        fig.tight_layout()
        fig.savefig(output_path, dpi=150)
        plt.close(fig)
        print(f"[Report] 流量图已保存: {output_path}")

    def plot_resource_usage(self, df: pd.DataFrame, output_path: str):
        """资源使用图 (CPU/内存/温度)"""
        fig, axes = plt.subplots(3, 1, figsize=(12, 9), sharex=True)

        hourly = df.resample('10min').agg({
            'cpu_usage_pct': 'mean',
            'memory_usage_pct': 'mean',
            'temperature_c': 'mean',
        })

        axes[0].plot(hourly.index, hourly['cpu_usage_pct'], color='#ffaa00', linewidth=1.2)
        axes[0].axhline(y=80, color='red', linestyle='--', alpha=0.5)
        axes[0].set_ylabel('CPU (%)', fontsize=11)
        axes[0].set_title('基站资源使用趋势', fontsize=14, fontweight='bold')
        axes[0].grid(True, alpha=0.3)

        axes[1].plot(hourly.index, hourly['memory_usage_pct'], color='#aa66ff', linewidth=1.2)
        axes[1].axhline(y=85, color='red', linestyle='--', alpha=0.5)
        axes[1].set_ylabel('内存 (%)', fontsize=11)
        axes[1].grid(True, alpha=0.3)

        axes[2].plot(hourly.index, hourly['temperature_c'], color='#ff4444', linewidth=1.2)
        axes[2].axhline(y=65, color='red', linestyle='--', alpha=0.7, label='高温告警 (65°C)')
        axes[2].set_ylabel('温度 (°C)', fontsize=11)
        axes[2].legend(loc='upper right')
        axes[2].grid(True, alpha=0.3)
        axes[2].xaxis.set_major_formatter(mdates.DateFormatter('%m/%d %H:%M'))

        fig.tight_layout()
        fig.savefig(output_path, dpi=150)
        plt.close(fig)
        print(f"[Report] 资源使用图已保存: {output_path}")

    # ========== 报表生成 ==========

    def generate_daily_report(self, date: str = None, output_dir: str = "reports") -> str:
        """生成日报"""
        if date is None:
            date = datetime.date.today().isoformat()

        os.makedirs(output_dir, exist_ok=True)

        start_time = f"{date} 00:00:00"
        end_time   = f"{date} 23:59:59"

        print(f"\n{'='*60}")
        print(f"  6G基站运行日报 — {date}")
        print(f"{'='*60}")

        self.load_data(start_time, end_time)

        if self.df is None or len(self.df) == 0:
            print("[ERROR] 无数据")
            return ""

        # 统计指标
        daily_summary = self.compute_daily_summary(self.df)
        stats = self.compute_statistics(self.df)

        print(f"\n--- 摘要 ---")
        print(f"  总流量:     {daily_summary['total_traffic_gb']} GB")
        print(f"  峰值用户:   {daily_summary['peak_users']}")
        print(f"  平均用户:   {daily_summary['avg_users']}")
        print(f"  最高温度:   {daily_summary['max_temp_c']}°C")
        print(f"  总告警数:   {daily_summary['total_alarms']}")
        print(f"  平均信号:   {daily_summary['avg_signal_dbm']} dBm")
        print(f"  可用率:     {daily_summary['availability_pct']}%")

        # 生成图表
        if HAS_PLOT_LIBS:
            self.plot_signal_strength(self.df, f"{output_dir}/{date}_signal.png")
            self.plot_traffic(self.df, f"{output_dir}/{date}_traffic.png")
            self.plot_resource_usage(self.df, f"{output_dir}/{date}_resource.png")

        # 生成HTML报表
        html_path = self._generate_html_report(date, daily_summary, stats, output_dir)
        print(f"\n[Report] 日报已生成: {html_path}")
        return html_path

    def _generate_html_report(self, date: str, summary: Dict, stats: Dict,
                               output_dir: str) -> str:
        """生成HTML格式报表"""
        html = f"""<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <meta charset="UTF-8">
    <title>6G基站运行日报 — {date}</title>
    <style>
        body {{ font-family: 'Microsoft YaHei', Arial, sans-serif; margin: 20px; background: #f0f2f5; }}
        .header {{ background: linear-gradient(135deg, #0a0e27, #1a2a5e); color: #00c8ff; padding: 30px; border-radius: 10px; margin-bottom: 20px; }}
        .header h1 {{ margin: 0; font-size: 24px; }}
        .header .date {{ color: #888; font-size: 14px; }}
        .cards {{ display: flex; gap: 15px; flex-wrap: wrap; margin-bottom: 20px; }}
        .card {{ background: white; padding: 20px; border-radius: 8px; flex: 1; min-width: 180px; box-shadow: 0 2px 8px rgba(0,0,0,0.1); }}
        .card .value {{ font-size: 28px; font-weight: bold; color: #0a0e27; }}
        .card .label {{ font-size: 12px; color: #888; margin-top: 5px; }}
        .chart {{ background: white; padding: 20px; border-radius: 8px; margin-bottom: 20px; box-shadow: 0 2px 8px rgba(0,0,0,0.1); }}
        .chart img {{ max-width: 100%; }}
        .table {{ width: 100%; border-collapse: collapse; background: white; border-radius: 8px; overflow: hidden; box-shadow: 0 2px 8px rgba(0,0,0,0.1); }}
        .table th {{ background: #0a0e27; color: #00c8ff; padding: 12px; text-align: left; }}
        .table td {{ padding: 10px 12px; border-bottom: 1px solid #eee; }}
        .table tr:hover {{ background: #f5f8ff; }}
    </style>
</head>
<body>
    <div class="header">
        <h1>6G车载基站 — 运行日报</h1>
        <div class="date">报告日期: {date} | 基站: BS-6G-001 | 生成时间: {datetime.datetime.now().strftime('%Y-%m-%d %H:%M:%S')}</div>
    </div>

    <div class="cards">
        <div class="card"><div class="value">{summary['total_traffic_gb']} GB</div><div class="label">总流量</div></div>
        <div class="card"><div class="value">{summary['peak_users']}</div><div class="label">峰值用户</div></div>
        <div class="card"><div class="value">{summary['avg_signal_dbm']} dBm</div><div class="label">平均信号</div></div>
        <div class="card"><div class="value">{summary['availability_pct']}%</div><div class="label">可用率</div></div>
        <div class="card"><div class="value">{summary['total_alarms']}</div><div class="label">告警数</div></div>
        <div class="card"><div class="value">{summary['max_temp_c']}°C</div><div class="label">最高温度</div></div>
    </div>
"""

        # 嵌入图表
        for chart_name, chart_title in [
            ('_signal.png', '信号强度趋势'),
            ('_traffic.png', '流量趋势'),
            ('_resource.png', '资源使用趋势'),
        ]:
            chart_path = f"{date}{chart_name}"
            if os.path.exists(f"{output_dir}/{chart_path}"):
                html += f"""    <div class="chart">
        <h3>{chart_title}</h3>
        <img src="{chart_path}" alt="{chart_title}">
    </div>
"""

        html += """</body></html>"""

        html_path = f"{output_dir}/{date}_report.html"
        with open(html_path, 'w', encoding='utf-8') as f:
            f.write(html)
        return html_path


def main():
    """命令行入口"""
    import argparse

    parser = argparse.ArgumentParser(description='6G基站报表生成器')
    parser.add_argument('--date', type=str, default=None,
                        help='报告日期 (YYYY-MM-DD), 默认今天')
    parser.add_argument('--output', type=str, default='reports',
                        help='输出目录 (默认: reports/)')
    parser.add_argument('--type', type=str, choices=['daily', 'weekly'], default='daily',
                        help='报表类型')

    args = parser.parse_args()

    generator = ReportGenerator()

    if args.type == 'daily':
        generator.generate_daily_report(date=args.date, output_dir=args.output)
    elif args.type == 'weekly':
        print("[Report] 周报功能开发中...")


if __name__ == '__main__':
    main()
