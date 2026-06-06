/**
 * 6G基站控制系统 - 通用JavaScript
 */

// ============ WebSocket 连接 ============
let ws = null;
let wsReconnectTimer = null;

function connectWebSocket(onMessage) {
    if (ws && ws.readyState === WebSocket.OPEN) return;

    const protocol = location.protocol === 'https:' ? 'wss:' : 'ws:';
    const wsUrl = protocol + '//' + location.host + '/ws/data';

    ws = new WebSocket(wsUrl);

    ws.onopen = function() {
        console.log('WebSocket 已连接');
        // 心跳
        setInterval(function() {
            if (ws.readyState === WebSocket.OPEN) {
                ws.send('ping');
            }
        }, 30000);
    };

    ws.onmessage = function(event) {
        try {
            const data = JSON.parse(event.data);
            if (data.type === 'station_data' && typeof onMessage === 'function') {
                onMessage(data);
            }
        } catch (e) {
            console.warn('WebSocket 数据解析失败:', e);
        }
    };

    ws.onclose = function() {
        console.log('WebSocket 断开，5秒后重连...');
        if (wsReconnectTimer) clearTimeout(wsReconnectTimer);
        wsReconnectTimer = setTimeout(function() {
            connectWebSocket(onMessage);
        }, 5000);
    };

    ws.onerror = function(err) {
        console.error('WebSocket 错误:', err);
        ws.close();
    };
}

// ============ 时间更新 ============
function updateClock() {
    const el = document.getElementById('currentTime');
    if (el) el.textContent = new Date().toLocaleString();
}
setInterval(updateClock, 1000);
if (document.getElementById('currentTime')) updateClock();

// ============ 工具函数 ============
function formatBytes(bytes) {
    if (bytes === 0) return '0 B';
    const k = 1024;
    const sizes = ['B', 'KB', 'MB', 'GB'];
    const i = Math.floor(Math.log(bytes) / Math.log(k));
    return parseFloat((bytes / Math.pow(k, i)).toFixed(2)) + ' ' + sizes[i];
}
