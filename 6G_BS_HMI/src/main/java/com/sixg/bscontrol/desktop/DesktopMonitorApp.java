package com.sixg.bscontrol.desktop;

import javafx.application.Application;
import javafx.application.Platform;
import javafx.geometry.Insets;
import javafx.geometry.Pos;
import javafx.scene.Scene;
import javafx.scene.chart.CategoryAxis;
import javafx.scene.chart.LineChart;
import javafx.scene.chart.NumberAxis;
import javafx.scene.chart.XYChart;
import javafx.scene.control.*;
import javafx.scene.layout.*;
import javafx.scene.paint.Color;
import javafx.scene.text.Font;
import javafx.scene.text.FontWeight;
import javafx.stage.Stage;

import java.time.LocalTime;
import java.time.format.DateTimeFormatter;
import java.util.Random;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;

/**
 * 桌面监控终端 — JavaFX 本地操作台监控程序
 * 功能：基站状态仪表盘、实时曲线、控制面板
 */
public class DesktopMonitorApp extends Application {

    private static final Random RANDOM = new Random();
    private final ScheduledExecutorService scheduler = Executors.newScheduledThreadPool(1);

    // 状态显示
    private Label stationNameLabel;
    private Label statusLabel;
    private Label freqLabel;
    private Label powerLabel;
    private Label signalLabel;
    private Label userCountLabel;
    private Label tempLabel;
    private Label uptimeLabel;

    // 实时曲线
    private LineChart<String, Number> signalChart;
    private XYChart.Series<String, Number> signalSeries;
    private int chartTick = 0;

    // 控制按钮
    private Button powerOnBtn;
    private Button powerOffBtn;
    private Button restartBtn;
    private Button resetBtn;

    @Override
    public void start(Stage primaryStage) {
        primaryStage.setTitle("6G车载基站 — 桌面监控终端 v1.0");

        BorderPane root = new BorderPane();
        root.setStyle("-fx-background-color: #0a0e27;");

        // 顶部标题栏
        root.setTop(createHeader());

        // 左侧状态面板
        root.setLeft(createStatusPanel());

        // 中央图表区
        root.setCenter(createChartPanel());

        // 右侧控制面板
        root.setRight(createControlPanel());

        Scene scene = new Scene(root, 1100, 700);
        primaryStage.setScene(scene);
        primaryStage.show();

        // 启动数据刷新
        startDataRefresh();
    }

    private HBox createHeader() {
        HBox header = new HBox();
        header.setStyle("-fx-background-color: #141a33; -fx-padding: 12px 20px;");
        header.setAlignment(Pos.CENTER_LEFT);

        Label title = new Label("◆ 6G 车载基站桌面监控终端");
        title.setFont(Font.font("Microsoft YaHei", FontWeight.BOLD, 18));
        title.setTextFill(Color.web("#00c8ff"));

        Label version = new Label("v1.0.0  |  " + LocalTime.now().format(DateTimeFormatter.ofPattern("HH:mm:ss")));
        version.setFont(Font.font("Consolas", 12));
        version.setTextFill(Color.web("#888888"));

        Region spacer = new Region();
        HBox.setHgrow(spacer, Priority.ALWAYS);

        header.getChildren().addAll(title, spacer, version);
        return header;
    }

    private VBox createStatusPanel() {
        VBox panel = new VBox(10);
        panel.setPadding(new Insets(15));
        panel.setPrefWidth(280);
        panel.setStyle("-fx-background-color: #0d1128;");

        Label sectionTitle = new Label("基站状态");
        sectionTitle.setFont(Font.font("Microsoft YaHei", FontWeight.BOLD, 14));
        sectionTitle.setTextFill(Color.web("#00c8ff"));

        stationNameLabel = createStatusRow("基站名称:", "6G车载基站-01", Color.WHITE);
        statusLabel      = createStatusRow("运行状态:", "ONLINE", Color.web("#00ff88"));
        freqLabel        = createStatusRow("频段:", "7.125 GHz", Color.WHITE);
        powerLabel       = createStatusRow("发射功率:", "40 dBm", Color.WHITE);
        signalLabel      = createStatusRow("信号强度:", "-45 dBm", Color.web("#00ff88"));
        userCountLabel   = createStatusRow("连接用户:", "128", Color.WHITE);
        tempLabel        = createStatusRow("设备温度:", "42°C", Color.web("#ffaa00"));
        uptimeLabel      = createStatusRow("运行时长:", "2h 35m", Color.WHITE);

        Separator sep = new Separator();
        sep.setStyle("-fx-background-color: #1e2a4a;");

        Label connTitle = new Label("连接状态");
        connTitle.setFont(Font.font("Microsoft YaHei", FontWeight.BOLD, 14));
        connTitle.setTextFill(Color.web("#00c8ff"));

        Label connStatus = new Label("● 已连接 (WebSocket)");
        connStatus.setFont(Font.font("Consolas", 12));
        connStatus.setTextFill(Color.web("#00ff88"));

        panel.getChildren().addAll(
            sectionTitle, stationNameLabel, statusLabel, freqLabel, powerLabel,
            signalLabel, userCountLabel, tempLabel, uptimeLabel,
            sep, connTitle, connStatus
        );
        return panel;
    }

    private Label createStatusRow(String label, String value, Color valueColor) {
        Label lbl = new Label(String.format("%-12s %s", label, value));
        lbl.setFont(Font.font("Consolas", 12));
        lbl.setTextFill(valueColor);
        lbl.setPadding(new Insets(2, 0, 2, 0));
        return lbl;
    }

    private VBox createChartPanel() {
        VBox panel = new VBox(10);
        panel.setPadding(new Insets(15));
        panel.setStyle("-fx-background-color: #0d1128;");

        Label chartTitle = new Label("信号强度实时监控");
        chartTitle.setFont(Font.font("Microsoft YaHei", FontWeight.BOLD, 14));
        chartTitle.setTextFill(Color.web("#00c8ff"));

        CategoryAxis xAxis = new CategoryAxis();
        xAxis.setLabel("时间");
        NumberAxis yAxis = new NumberAxis(-90, -30, 10);
        yAxis.setLabel("信号强度 (dBm)");

        signalChart = new LineChart<>(xAxis, yAxis);
        signalChart.setTitle("6G信号强度实时曲线");
        signalChart.setPrefHeight(350);
        signalChart.setAnimated(false);
        signalChart.setLegendVisible(false);
        signalChart.setStyle("-fx-background-color: #0a0e27;");

        signalSeries = new XYChart.Series<>();
        signalChart.getData().add(signalSeries);

        // 添加阈值线数据（-60dBm 告警线）
        XYChart.Series<String, Number> thresholdSeries = new XYChart.Series<>();
        thresholdSeries.setName("告警阈值 (-60dBm)");
        signalChart.getData().add(thresholdSeries);

        panel.getChildren().addAll(chartTitle, signalChart);
        return panel;
    }

    private VBox createControlPanel() {
        VBox panel = new VBox(12);
        panel.setPadding(new Insets(15));
        panel.setPrefWidth(220);
        panel.setStyle("-fx-background-color: #0d1128;");

        Label ctrlTitle = new Label("基站控制");
        ctrlTitle.setFont(Font.font("Microsoft YaHei", FontWeight.BOLD, 14));
        ctrlTitle.setTextFill(Color.web("#00c8ff"));

        powerOnBtn  = createCtrlButton("开机", "#00ff88");
        powerOffBtn = createCtrlButton("关机", "#ff4444");
        restartBtn  = createCtrlButton("重启", "#ffaa00");
        resetBtn    = createCtrlButton("复位", "#ff8800");

        powerOnBtn.setOnAction(e -> sendCommand("POWER_ON"));
        powerOffBtn.setOnAction(e -> sendCommand("POWER_OFF"));
        restartBtn.setOnAction(e -> sendCommand("RESTART"));
        resetBtn.setOnAction(e -> sendCommand("RESET"));

        Separator sep = new Separator();
        sep.setStyle("-fx-background-color: #1e2a4a;");

        Label logTitle = new Label("操作日志");
        logTitle.setFont(Font.font("Microsoft YaHei", FontWeight.BOLD, 14));
        logTitle.setTextFill(Color.web("#00c8ff"));

        TextArea logArea = new TextArea();
        logArea.setPrefHeight(200);
        logArea.setEditable(false);
        logArea.setStyle("-fx-control-inner-background: #0a0e27; -fx-text-fill: #00c8ff; -fx-font-family: Consolas; -fx-font-size: 11px;");
        logArea.setText("[16:30] 系统启动\n[16:31] 连接基站: 6G车载基站-01\n[16:32] 状态: ONLINE\n");

        panel.getChildren().addAll(
            ctrlTitle, powerOnBtn, powerOffBtn, restartBtn, resetBtn,
            sep, logTitle, logArea
        );
        return panel;
    }

    private Button createCtrlButton(String text, String colorHex) {
        Button btn = new Button(text);
        btn.setMaxWidth(Double.MAX_VALUE);
        btn.setPrefHeight(40);
        btn.setFont(Font.font("Microsoft YaHei", FontWeight.BOLD, 14));
        btn.setStyle(String.format(
            "-fx-background-color: %s; -fx-text-fill: white; " +
            "-fx-background-radius: 6px; -fx-cursor: hand;", colorHex));
        btn.setOnMouseEntered(e ->
            btn.setStyle(String.format(
                "-fx-background-color: derive(%s, 20%%); -fx-text-fill: white; " +
                "-fx-background-radius: 6px; -fx-cursor: hand;", colorHex)));
        btn.setOnMouseExited(e ->
            btn.setStyle(String.format(
                "-fx-background-color: %s; -fx-text-fill: white; " +
                "-fx-background-radius: 6px; -fx-cursor: hand;", colorHex)));
        return btn;
    }

    private void sendCommand(String cmd) {
        System.out.println("[DesktopMonitor] 发送指令: " + cmd);
        // 实际应通过 REST API 或 WebSocket 下发指令
        Platform.runLater(() -> {
            Alert alert = new Alert(Alert.AlertType.INFORMATION);
            alert.setTitle("指令下发");
            alert.setHeaderText("指令: " + cmd);
            alert.setContentText("指令已发送到基站");
            alert.show();
        });
    }

    private void startDataRefresh() {
        scheduler.scheduleAtFixedRate(() -> {
            Platform.runLater(this::refreshData);
        }, 0, 3, TimeUnit.SECONDS);
    }

    private void refreshData() {
        // 模拟数据刷新
        int signalDbm = -45 + RANDOM.nextInt(10) - 5;
        int users = 120 + RANDOM.nextInt(20);
        double temp = 40 + RANDOM.nextDouble() * 5;
        long uptimeMinutes = 155 + chartTick / 20;

        signalLabel.setText(String.format("%-12s %d dBm", "信号强度:", signalDbm));
        userCountLabel.setText(String.format("%-12s %d", "连接用户:", users));
        tempLabel.setText(String.format("%-12s %.1f°C", "设备温度:", temp));
        uptimeLabel.setText(String.format("%-12s %dh %dm", "运行时长:",
            uptimeMinutes / 60, uptimeMinutes % 60));

        // 更新曲线
        String timeLabel = String.format("T+%d", chartTick);
        signalSeries.getData().add(new XYChart.Data<>(timeLabel, signalDbm));

        // 保留最近30个点
        if (signalSeries.getData().size() > 30) {
            signalSeries.getData().remove(0);
        }

        // 更新阈值线
        if (signalChart.getData().size() > 1) {
            XYChart.Series<String, Number> threshold = signalChart.getData().get(1);
            threshold.getData().clear();
            threshold.getData().add(new XYChart.Data<>(timeLabel, -60));
        }

        chartTick++;
    }

    @Override
    public void stop() {
        scheduler.shutdown();
        System.out.println("[DesktopMonitor] 桌面监控终端已关闭");
    }

    public static void main(String[] args) {
        launch(args);
    }
}
