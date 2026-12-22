#include <Arduino.h>
#include <DHT.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "config.h"
#include "threshold.h"

extern const char INDEX_HTML[] asm("_binary_web_index_html_start");

const int MEASUREMENT_COUNT = 4;

struct Parcel {
	const ParcelPins& pins;
	DHT dht;
	Measurement measurements[MEASUREMENT_COUNT] = {
		{"soil", 30, 70, 3},
		{"temperature", 10, 30, 2},
		{"humidity", 30, 70, 3},
		{"rain", 0, 23, 5, true},
	};

	explicit Parcel(const ParcelPins& pins) : pins(pins), dht(pins.dht, DHT11) {}
};

Parcel parcels[PARCEL_COUNT] = {Parcel(PARCEL_PINS[0]), Parcel(PARCEL_PINS[1])};
WebServer server(80);
Preferences preferences;
unsigned long lastMeasureMs = 0;

// 0 okuması kopuk veya kısa devre sensör demektir; kuru sensör 4095'e yakın okur.
float readPercent(uint8_t pin, int rawDry, int rawWet) {
	int total = 0;
	for (int i = 0; i < 8; i++) {
		total += analogRead(pin);
		delay(2);
	}
	int raw = total / 8;
	return raw == 0 ? NAN : toPercent(raw, rawDry, rawWet);
}

const char* statusName(Status status) {
	switch (status) {
		case Status::Low: return "low";
		case Status::High: return "high";
		case Status::Fault: return "fault";
		default: return "normal";
	}
}

String dataJson() {
	String json = "{\"parcels\":[";
	for (int p = 0; p < PARCEL_COUNT; p++) {
		json += p ? ",{" : "{";
		for (int m = 0; m < MEASUREMENT_COUNT; m++) {
			const Measurement& item = parcels[p].measurements[m];
			if (m) json += ",";
			json += "\"" + String(item.name) + "\":{\"value\":" + (isnan(item.value) ? String("null") : String(item.value, 1));
			json += ",\"status\":\"" + String(statusName(item.status)) + "\"";
			json += ",\"min\":" + (item.upperOnly ? String("null") : String(item.min, 1));
			json += ",\"max\":" + String(item.max, 1) + "}";
		}
		json += "}";
	}
	return json + "]}";
}

void measure() {
	for (Parcel& parcel : parcels) {
		parcel.measurements[0].update(readPercent(parcel.pins.soil, SOIL_RAW_DRY, SOIL_RAW_WET));
		parcel.measurements[1].update(parcel.dht.readTemperature());
		parcel.measurements[2].update(parcel.dht.readHumidity());
		parcel.measurements[3].update(readPercent(parcel.pins.rain, RAIN_RAW_DRY, RAIN_RAW_WET));
	}
	Serial.println(dataJson());
}

String limitKey(int parcel, int measurement, const char* limit) {
	return "p" + String(parcel) + "m" + String(measurement) + limit;
}

void loadLimits() {
	for (int p = 0; p < PARCEL_COUNT; p++) {
		for (int m = 0; m < MEASUREMENT_COUNT; m++) {
			Measurement& item = parcels[p].measurements[m];
			item.setLimits(
				preferences.getFloat(limitKey(p, m, "min").c_str(), item.min),
				preferences.getFloat(limitKey(p, m, "max").c_str(), item.max));
		}
	}
}

bool parseNumber(const String& text, float& number) {
	char* end;
	number = strtof(text.c_str(), &end);
	return text.length() > 0 && *end == '\0';
}

void handleLimits() {
	int p = server.arg("parcel").toInt() - 1;
	if (p < 0 || p >= PARCEL_COUNT) return server.send(400, "text/plain", "Parsel bulunamadi");

	for (int m = 0; m < MEASUREMENT_COUNT; m++) {
		Measurement& item = parcels[p].measurements[m];
		if (server.arg("measurement") != item.name) continue;

		float min = item.min;
		float max;
		bool valid = parseNumber(server.arg("max"), max) && (item.upperOnly || parseNumber(server.arg("min"), min));
		if (!valid || !item.setLimits(min, max)) return server.send(400, "text/plain", "Aralik gecersiz veya cok dar");

		preferences.putFloat(limitKey(p, m, "min").c_str(), min);
		preferences.putFloat(limitKey(p, m, "max").c_str(), max);
		return server.send(200, "application/json", dataJson());
	}
	server.send(400, "text/plain", "Olcum bulunamadi");
}

void setup() {
	Serial.begin(115200);
	analogReadResolution(12);
	for (Parcel& parcel : parcels) parcel.dht.begin();
	preferences.begin("limits");
	loadLimits();

	WiFi.mode(WIFI_AP);
	if (WiFi.softAP(WIFI_NAME, WIFI_PASSWORD, WIFI_CHANNEL)) {
		Serial.printf("Ag acildi: %s, adres: http://%s\n", WIFI_NAME, WiFi.softAPIP().toString().c_str());
	} else {
		Serial.println("HATA: Wi-Fi agi acilamadi");
	}

	server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", INDEX_HTML); });
	server.on("/api/data", HTTP_GET, [] { server.send(200, "application/json", dataJson()); });
	server.on("/api/limits", HTTP_POST, handleLimits);
	server.begin();
}

void loop() {
	server.handleClient();
	if (lastMeasureMs == 0 || millis() - lastMeasureMs >= MEASURE_INTERVAL_MS) {
		lastMeasureMs = millis();
		measure();
	}
}
