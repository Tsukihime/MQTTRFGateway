#include "radio.h"
#include "Log.h"
#include <RF24.h>
#include <RFM69.h>
#include "Config.h"
#include <MQTTGateway.h>
#include <MqttConnectionManager.h>

extern MqttConnectionManager mqtt;

void mqtt_log(const char* topic, const uint8_t* payload, unsigned int length) {
    Serial.println("MQTT: Publish binary data: " + String(topic));
    char data[256];
    unsigned int safeLength = min(length, sizeof(data) - 1);
    memcpy(data, payload, safeLength);
    data[safeLength] = '\0';

    Log::add(topic, String(data));
}

MQTTGatewayReceiver<2048> receiver(
    [](const char* topic, uint8_t* payload, uint16_t payload_length, bool retained) {
        mqtt.publish(topic, payload, payload_length, retained);
        mqtt_log(topic, payload, payload_length);
    }
);

const uint16_t NODE_ID   = 1;       // ID этого узла (приёмник)
const uint8_t NETWORK_ID = 42;      // ID сети (должен совпадать с передатчиком)
const uint8_t FREQUENCY  = RF69_433MHZ;
const char ENCRYPTION_KEY[17] = { "MQTTGateway_42MY" }; // Ключ шифрования (NULL = без шифрования)

RFM69 rfm69(4, 5);

RF24 nrf24(16, 15);
const uint8_t address[6] = { "NrfMQ" };
const uint8_t channel = 0x6f;
bool radioOk = false;

void Radio::init() {
    if (!rfm69.initialize(FREQUENCY, NODE_ID, NETWORK_ID)) {
        Serial.println(F("❌ RFM69 initialization failed!"));
        return;
    }
    Serial.println(F("✅ RFM69 radio initialized!"));
    rfm69.setPowerLevel(31);

    if (ENCRYPTION_KEY != NULL) {
        rfm69.encrypt(ENCRYPTION_KEY);
        Serial.println(F("🔒 RFM69 Encryption enabled"));
    }

    if (!nrf24.begin()) {
        Serial.println(F("❌ NRF24 radio hardware is not responding!!"));
        return;
    }
    Serial.println(F("✅ NRF24 radio initialized!"));
    radioOk = true;

    nrf24.setPALevel(RF24_PA_HIGH, true); // уровень питания усилителя RF24_PA_MIN, RF24_PA_LOW, RF24_PA_HIGH and RF24_PA_MAX
    nrf24.enableDynamicPayloads();
    nrf24.setDataRate(RF24_250KBPS);  // RF24_250KBPS, RF24_1MBPS или RF24_2MBPS
    nrf24.setCRCLength(RF24_CRC_16);  // размер контрольной суммы 8 bit или 16 bit RF24_CRC_DISABLED RF24_CRC_16
    nrf24.setChannel(channel);        // установка канала
    nrf24.setAutoAck(true);           // автоответ
    nrf24.openReadingPipe(1, address);// открыть трубу на приём
    nrf24.startListening();           // приём

    Serial.println(F("📡 Listening for packets..."));
}

void sendUnparsedPacket(const uint8_t* packet, uint8_t payloadSize) {
    String topic = Config::getMqttPrefix() + "unparsed";
    mqtt.publish(topic.c_str(), packet, payloadSize);
    mqtt_log(topic.c_str(), packet, payloadSize);
}

void Radio::loop() {
    uint8_t data[32];
    if (!radioOk) return;

    while (nrf24.available()) {
        uint8_t payloadSize = nrf24.getDynamicPayloadSize();
        nrf24.read(data, payloadSize);
        if (!receiver.parsePacket(data, payloadSize)) {
            sendUnparsedPacket(data, payloadSize);
        }
    }

    if (rfm69.receiveDone()) {
        // IMPORTANT: parse packet BEFORE sendACK() — after ACK the library overwrites rfm69.DATA/DATALEN
        int8_t rssi_to_send = static_cast<int8_t>(rfm69.RSSI);
        if (!receiver.parsePacket(rfm69.DATA, rfm69.DATALEN)) {
            sendUnparsedPacket(rfm69.DATA, rfm69.DATALEN);
        }

        if (rfm69.ACKRequested()) {            
            delay(2); // Small delay to ensure the remote node has switched to RX mode before sending ACK
            rfm69.sendACK(&rssi_to_send, 1);
        }
    }
}
