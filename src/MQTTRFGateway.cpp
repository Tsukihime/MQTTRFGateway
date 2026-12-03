#include <ArduinoOTA.h>
#include <Ticker.h>

#include "radio.h"
#include "Config.h"
#include "Log.h"
#include <ApSettingsManager.h>
#include <MqttConnectionManager.h>

Ticker ticker;
Ticker ticker_log;
ApSettingsManager apManager;
MqttConnectionManager mqtt;

#include "webpage_embed.h"

void setupWebpage() {
    apManager.server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse_P(
            200, 
            "text/html",
            INDEX_HTML_GZ, 
            INDEX_HTML_GZ_LEN
        );
        response->addHeader("Content-Encoding", "gzip");
        request->send(response);
    });
}

void setup() {
    Serial.begin(115200);
    Serial.println();

    String customParameters = R"([{
        "title": "Настройки MQTT",
        "rows": [
            {"name": "mqttServer", "type": "text", "title": "Сервер:", "value": "192.168.0.1"},
            {"name": "mqttPort", "type": "number", "title": "Порт:", "value": "1883"},
            {"name": "mqttLogin", "type": "text", "title": "Логин:", "value": ""},
            {"name": "mqttPassword", "type": "password", "title": "Пароль:", "value": ""}
        ]
    }])";

    apManager.begin(Config::getDeviceName());
    apManager.setCustomParameters(customParameters);
    setupWebpage();

    String mqttClientId = Config::getDeviceName() + "-" + Config::getDeviceId();
    mqtt.begin(
        apManager.getParameter("mqttServer").c_str(), 
        apManager.getParameter("mqttPort").toInt(),
        mqttClientId.c_str(),
        apManager.getParameter("mqttLogin").c_str(), 
        apManager.getParameter("mqttPassword").c_str()
    );

    ArduinoOTA.setHostname(Config::getDeviceName().c_str());
    ArduinoOTA.begin();
    Radio::init();

    mqtt.onConnect([]() {
        String topic = Config::getMqttPrefix() + "log";
        mqtt.publish(topic.c_str(), "Start!");
    });

    ticker_log.attach(5, []() {
        String log = Log::getLogJson();
        apManager.setLogJson(log);
    });
}

void loop() {
    apManager.handle();
    ArduinoOTA.handle();
    mqtt.loop();
    Radio::loop();
}
