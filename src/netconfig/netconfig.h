#pragma once

class NetConfig {
public:
    // 初始化并连接 Wi-Fi，如果失败会自动开启名为 "PaperColor_AP" 的配网热点
    // timeoutSec: 配网页面无人操作的超时关闭时间（秒），默认3分钟，防止挂死耗电
    static bool connect(int timeoutSec = 180);
};