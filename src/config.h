#pragma once

#include <Arduino.h>

// Wi-Fi ağı: şifre en az 8 karakter olmalı.
const char* const WIFI_NAME = "DeneyapIzleme";
const char* const WIFI_PASSWORD = "12345678";
const int WIFI_CHANNEL = 6;

const unsigned long MEASURE_INTERVAL_MS = 2000;

// Sayfa bu süre boyunca veri istemezse bağlantı kopmuş sayılır ve ölçümler SD karta yazılır.
const unsigned long PAGE_TIMEOUT_MS = 6000;
const unsigned long SD_RETRY_MS = 30000;
const char* const LOG_PATH = "/olcumler.csv";

struct SdPins {
	int8_t sck, miso, mosi, cs;
};

// İlk Deneyap Kart'ta SD kart yuvası yok.
#ifdef ARDUINO_DYDK
const SdPins SD_PINS = {-1, -1, -1, -1};
#else
const SdPins SD_PINS = {SDCK, SDMI, SDMO, SDCS};
#endif

struct ParcelPins {
	uint8_t dht;
	uint8_t soil;
	uint8_t rain;
};

const int PARCEL_COUNT = 2;
const ParcelPins PARCEL_PINS[PARCEL_COUNT] = {
	{D0, A0, A2},
	{D1, A1, A3},
};

// Kalibrasyon: sensörün %0 ve %100 kabul edilen ham değerleri (0-4095).
const int SOIL_RAW_DRY = 4095;
const int SOIL_RAW_WET = 1500;
const int RAIN_RAW_DRY = 4095;
const int RAIN_RAW_WET = 1500;
