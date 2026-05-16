#include <M5Unified.h>
#include "netconfig/netconfig.h"
#include "apps/news/news.h"

const char* RSS_URL = "https://www.ifanr.com/feed";

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);
    Serial.begin(115200);

    M5.Display.clear(WHITE);

    if (NetConfig::connect(180)) {
        
        NewsApp::startCarousel(RSS_URL);
    }
}

void loop() {
}