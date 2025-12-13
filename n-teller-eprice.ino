#include <Arduino.h>
#include <MiniShell.h>
#include <LedControl.h>
#include <WiFiManager.h>

#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ArduinoJson.h>

static MiniShell shell(&Serial);
static LedControl display(13, 14, 15);
static WiFiClient wifiClient;
static WiFiClientSecure wifiClientSecure;
static JsonDocument jsonFilter;

static void show_number(const char *number)
{
    display.clearDisplay(0);

    int index = 0;
    for (size_t i = 0; i < strlen(number); i++) {
        char c = number[i];
        bool dp = number[i + 1] == '.';
        if (dp) {
            i++;
        }
        display.setChar(0, index++, c, dp);
    }
}

static void format_price(char buf[], float cent)
{
    if (cent <= -100.0) {
        // -123
        sprintf(buf, "%.0f", cent);
    } else if (cent <= -10.00) {
        // -12.3
        sprintf(buf, "%.1f", cent);
    } else if (cent < 0.0) {
        // -1.23
        sprintf(buf, "%.2f", cent);
    } else if (cent < 10.0) {
        // 1.234
        sprintf(buf, "%.3f", cent);
    } else if (cent < 100.0) {
        // 12.34
        sprintf(buf, "%.2f", cent);
    } else {
        // 123.4
        sprintf(buf, "%.1f", cent);
    }
}

static int do_price(int argc, char *argv[])
{
    char buf[16];

    if (argc < 2) {
        return -1;
    }
    float f = atof(argv[1]);
    format_price(buf, f);
    printf("price='%s'\n", buf);
    show_number(buf);
    return 0;
}

static int do_http(int argc, char *argv[])
{
    HTTPClient http;

    http.begin(wifiClientSecure, "https://stofradar.nl/electricity/price");
    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        Serial.printf("HTTP GET failed, code = %d\n", httpCode);
        return -1;
    }

    jsonFilter["current"]["price"] = true;

    JsonDocument doc;
    WiFiClient & stream = http.getStream();
    DeserializationError err =
        deserializeJson(doc, stream, DeserializationOption::Filter(jsonFilter));
    http.end();

    if (err) {
        Serial.printf("JSON error: %s\n", err.c_str());
        return -1;
    }

    float price = doc["current"]["price"];
    printf("Price = %.2f\n", price);

    char buf[16];
    format_price(buf, price / 10.0);
    show_number(buf);

    return 0;
}

const cmd_t commands[] = {
    { "http", do_http, "Fetch price from stofradar.nl" },
    { "price", do_price, "<price> Show price" },
    { NULL, NULL, NULL }
};

void setup(void)
{
    Serial.begin(115200);

    display.shutdown(0, false);
    display.clearDisplay(0);
    display.setIntensity(0, 2);

    printf("Starting WIFI manager (%s)...\n", WiFi.SSID().c_str());
    WiFiManager wifiManager;
    wifiManager.autoConnect("n-teller");

    wifiClientSecure.setInsecure();
}

void loop(void)
{
    static int last_minute = -1;

    shell.process(">", commands);

    int minute = millis() / 60000;
    if (minute != last_minute) {
        last_minute = minute;
        do_http(0, NULL);
    }
}
