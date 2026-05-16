#include <HTTPClient.h> 
#include <WiFiClientSecure.h>
#include "news.h"
#include <M5Unified.h>

static M5Canvas canvas(&M5.Display);

// 🛠️ 纯 C++ 内存扫描：从 JPG 二进制数据流中秒解析宽高，不依赖外部库
bool parseJpgSizeMemory(const uint8_t* buf, size_t len, int* width, int* height) {
    if (len < 4 || buf[0] != 0xFF || buf[1] != 0xD8) return false; // 不是标准的 JPG

    size_t i = 2;
    while (i < len - 4) {
        if (buf[i] != 0xFF) {
            i++;
            continue;
        }
        uint8_t marker = buf[i + 1];
        if (marker == 0xC0 || marker == 0xC1 || marker == 0xC2 || marker == 0xC3) {
            if (i + 9 >= len) return false;
            *height = (buf[i + 5] << 8) | buf[i + 6];
            *width  = (buf[i + 7] << 8) | buf[i + 8];
            return true;
        } else {
            size_t blockLength = (buf[i + 2] << 8) | buf[i + 3];
            i += blockLength + 2;
        }
    }
    return false;
}

// 精准图文拼装函数（支持等比并返回图片的实际渲染高度）
int downloadJpgToCanvas(const String& url, M5Canvas* targetCanvas, int startY, int maxW, int maxH) {
    if (url.length() == 0) return 0;

    WiFiClientSecure secureClient;
    secureClient.setInsecure(); 

    HTTPClient http;
    String httpsUrl = url;
    if (httpsUrl.startsWith("http://")) {
        httpsUrl.replace("http://", "https://");
    }

    if (httpsUrl.indexOf("?") == -1) {
        httpsUrl += "?imageMogr2/thumbnail/" + String(maxW) + "x" + String(maxH) + ">/format/jpg";
    } else {
        httpsUrl += "&imageMogr2/thumbnail/" + String(maxW) + "x" + String(maxH) + ">/format/jpg";
    }

    http.begin(secureClient, httpsUrl);
    http.setUserAgent("Mozilla/5.0");
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    int httpCode = http.GET();
    if (httpCode != 200) {
        http.end();
        return 0;
    }

    int contentLength = http.getSize();
    if (contentLength <= 0) {
        http.end();
        return 0;
    }

    uint8_t* imgBuffer = (uint8_t*)ps_malloc(contentLength);
    if (imgBuffer == nullptr) {
        http.end();
        return 0;
    }

    WiFiClient* stream = http.getStreamPtr();
    int bytesRead = 0;
    while (http.connected() && bytesRead < contentLength) {
        int available = stream->available();
        if (available > 0) {
            int toRead = min(available, 2048);
            stream->readBytes(imgBuffer + bytesRead, toRead);
            bytesRead += toRead;
        }
        delay(1);
    }
    http.end();

    int imgW = 0, imgH = 0;
    if (parseJpgSizeMemory(imgBuffer, bytesRead, &imgW, &imgH)) {
        int renderX = (400 - imgW) / 2;
        targetCanvas->drawJpg(imgBuffer, bytesRead, renderX, startY);
        free(imgBuffer);
        return imgH; 
    }

    targetCanvas->drawJpg(imgBuffer, bytesRead, (400 - maxW)/2, startY);
    free(imgBuffer);
    return maxH; 
}

void NewsApp::startCarousel(const char* rssUrl) {
    if (WiFi.status() != WL_CONNECTED) return;

    HTTPClient http;
    http.begin(rssUrl);
    http.setUserAgent("Mozilla/5.0"); 
    int httpCode = http.GET();
    if (httpCode != 200) {
        http.end();
        return;
    }
    String payload = http.getString();
    http.end(); 

    const int MAX_NEWS = 5;
    SimpleNews newsList[MAX_NEWS];
    int newsCount = 0;
    int searchPos = 0;

    int firstItem = payload.indexOf("<item>");
    if (firstItem != -1) searchPos = firstItem;

    while (newsCount < MAX_NEWS) {
        int itemStart = payload.indexOf("<item>", searchPos);
        if (itemStart == -1) break; 
        int itemEnd = payload.indexOf("</item>", itemStart);
        if (itemEnd == -1) break;

        String itemStr = payload.substring(itemStart, itemEnd);
        int tStart = itemStr.indexOf("<title>");
        int tEnd = itemStr.indexOf("</title>");
        int lStart = itemStr.indexOf("<link>");
        int lEnd = itemStr.indexOf("</link>");
        int iStart = itemStr.indexOf("<image>");
        int iEnd = itemStr.indexOf("</image>");

        if (tStart != -1 && tEnd != -1 && lStart != -1 && lEnd != -1) {
            String title = itemStr.substring(tStart + 7, tEnd);
            String url = itemStr.substring(lStart + 6, lEnd);
            String picUrl = (iStart != -1 && iEnd != -1) ? itemStr.substring(iStart + 7, iEnd) : "";

            if (title.indexOf("CDATA[") != -1) title = title.substring(title.indexOf("CDATA[") + 6, title.lastIndexOf("]]>"));
            if (url.indexOf("CDATA[") != -1) url = url.substring(url.indexOf("CDATA[") + 6, url.lastIndexOf("]]>"));
            if (picUrl.indexOf("CDATA[") != -1) picUrl = picUrl.substring(picUrl.indexOf("CDATA[") + 6, picUrl.lastIndexOf("]]>"));
            
            title.trim(); url.trim(); picUrl.trim();
            newsList[newsCount].title = title;
            newsList[newsCount].url = url;
            newsList[newsCount].picUrl = picUrl;
            newsCount++;
        }
        searchPos = itemEnd + 7;
    }

    if (newsCount == 0) return;

    if (canvas.getBuffer() == nullptr) {
        canvas.setColorDepth(8); 
        canvas.createSprite(400, 600); 
    }

    int currentIndex = 0;
    while (true) {
        canvas.startWrite();
        canvas.clear(WHITE); 

        int padding = 28;
        int usableWidth = 400 - (padding * 2); 

        canvas.setFont(&fonts::efontCN_14); 
        canvas.setTextColor(BLACK); 
        canvas.drawString("IFANR DIGITAL TRENDS", padding, 22);
        
        String pageStr = String(currentIndex + 1) + " / " + String(newsCount);
        int pageW = canvas.textWidth(pageStr.c_str());
        canvas.drawString(pageStr, 400 - padding - pageW, 22);
        
        canvas.fillRect(padding, 45, usableWidth, 2, canvas.color565(180, 180, 180));

        canvas.setFont(&fonts::efontCN_24);
        canvas.setTextWrap(false);
        canvas.setTextColor(BLACK); 
        canvas.setTextSize(1.0);

        int titleStartY = 75;
        int customLineSpace = 8;
        int fontHeight = canvas.fontHeight();
        
        String fullTitle = newsList[currentIndex].title;
        String currentLineBuffer = "";
        int lineCount = 0;

        size_t strLen = fullTitle.length();
        for (size_t i = 0; i < strLen; ) {
            unsigned char c = fullTitle[i];
            String nextChar = "";

            if (c < 0x80) { nextChar = fullTitle.substring(i, i + 1); i += 1; }
            else if ((c & 0xE0) == 0xC0) { nextChar = fullTitle.substring(i, i + 2); i += 2; }
            else if ((c & 0xF0) == 0xE0) { nextChar = fullTitle.substring(i, i + 3); i += 3; }
            else if ((c & 0xF8) == 0xF0) { nextChar = fullTitle.substring(i, i + 4); i += 4; }
            else { nextChar = fullTitle.substring(i, i + 1); i += 1; }

            String testStr = currentLineBuffer + nextChar;
            int testWidth = canvas.textWidth(testStr.c_str());

            if (testWidth > usableWidth) {
                int lineY = titleStartY + lineCount * (fontHeight + customLineSpace);
                canvas.setCursor(padding, lineY);
                canvas.print(currentLineBuffer);

                currentLineBuffer = nextChar;
                lineCount++;
            } else {
                currentLineBuffer += nextChar;
            }
        }

        if (currentLineBuffer.length() > 0) {
            int lineY = titleStartY + lineCount * (fontHeight + customLineSpace);
            canvas.setCursor(padding, lineY);
            canvas.print(currentLineBuffer);
            lineCount++;
        }

        int currentY = titleStartY + lineCount * (fontHeight + customLineSpace) + 20; 

        bool hasPic = (newsList[currentIndex].picUrl.length() > 0);
        if (hasPic) {
            int maxImgH = 220;
            int actualImgH = downloadJpgToCanvas(newsList[currentIndex].picUrl, &canvas, currentY, usableWidth, maxImgH);
            
            if (actualImgH > 0) {
                currentY += actualImgH + 28; 
            } else {
                canvas.drawFastHLine(padding, currentY, usableWidth, canvas.color565(240, 240, 240));
                currentY += 20;
            }
        }

        int qrSize = 100; 
        int footerH = 140; 
        int footerY = 600 - footerH;

        canvas.fillRect(0, footerY, 400, footerH, canvas.color565(242, 242, 242));
        canvas.drawFastHLine(0, footerY, 400, canvas.color565(220, 220, 220));

        canvas.setFont(&fonts::efontCN_14);
        canvas.setTextSize(1.0);
        canvas.setTextColor(canvas.color565(60, 60, 60));
        
        int textStartY = footerY + (footerH - 40) / 2; 

        canvas.setCursor(padding, textStartY);
        canvas.print("微信扫码阅读原文");

        canvas.setCursor(padding, textStartY + 22);
        canvas.print("关注爱范儿早报");

        int qrX = 400 - padding - qrSize;
        int qrY = footerY + (footerH - qrSize) / 2;
        canvas.qrcode(newsList[currentIndex].url.c_str(), qrX, qrY, qrSize, 3);
        canvas.endWrite();

        Serial.println("[UI] Flush started...");
        canvas.pushSprite(0, 0);
        M5.Display.display(); 
        Serial.println("[UI] Flush completed.");

        currentIndex = (currentIndex + 1) % newsCount;
        delay(60 * 1000); 
    }
}