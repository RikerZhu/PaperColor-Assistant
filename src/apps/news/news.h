#pragma once
#include <Arduino.h>

// 单条新闻结构体
struct SimpleNews {
    String title;
    String url;
    String picUrl;
};

class NewsApp {
public:
    // 传入免费的 RSS 链接，开启每分钟一页的图文轮播
    static void startCarousel(const char* rssUrl);
};