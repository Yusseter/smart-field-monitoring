#include <Arduino.h>
#include <DHTesp.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "config.h"
#include "threshold.h"

extern const char INDEX_HTML[] asm("_binary_web_index_html_start");

const int MEASUREMENT_COUNT = 4;

struct Parcel {
	const ParcelPins& pins;
	DHTesp dht;
	int soilRaw = 0;
	int rainRaw = 0;
	Measurement measurements[MEASUREMENT_COUNT] = {
		{"soil", 30, 70, 3},
		{"temperature", 10, 30, 2},
		{"humidity", 30, 70, 3},
		{"rain", 0, 23, 5, true},
	};

	explicit Parcel(const ParcelPins& pins) : pins(pins) {}
};

Parcel parcels[PARCEL_COUNT] = {Parcel(PARCEL_PINS[0]), Parcel(PARCEL_PINS[1])};
WebServer server(80);
Preferences preferences;
unsigned long lastMeasureMs = 0;
bool wifiReady = false;

int readAverage(uint8_t pin) {
	int total = 0;
	for (int i = 0; i < 8; i++) {
		total += analogRead(pin);
		delay(2);
	}
	return total / 8;
}

// 0 okuması kopuk veya kısa devre sensör demektir; kuru sensör 4095'e yakın okur.
float sensorPercent(int raw, int rawDry, int rawWet) {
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
		parcel.soilRaw = readAverage(parcel.pins.soil);
		parcel.rainRaw = readAverage(parcel.pins.rain);
		TempAndHumidity air = parcel.dht.getTempAndHumidity();
		parcel.measurements[0].update(sensorPercent(parcel.soilRaw, SOIL_RAW_DRY, SOIL_RAW_WET));
		parcel.measurements[1].update(air.temperature);
		parcel.measurements[2].update(air.humidity);
		parcel.measurements[3].update(sensorPercent(parcel.rainRaw, RAIN_RAW_DRY, RAIN_RAW_WET));
	}
}

// Ağ bilgisi her seferinde yazılır; seri monitör açılıştan sonra bağlanınca ilk satırlar görünmez.
void printReport() {
	Serial.printf("Wi-Fi: %s %s, adres: http://%s, bagli cihaz: %d\n", WIFI_NAME, wifiReady ? "acik" : "ACILAMADI",
		WiFi.softAPIP().toString().c_str(), WiFi.softAPgetStationNum());
	for (int p = 0; p < PARCEL_COUNT; p++) {
		const Measurement* items = parcels[p].measurements;
		Serial.printf("Parsel %d: toprak %%%.0f (ham %d, %s), sicaklik %.1f C (%s), nem %%%.0f (%s), yagmur %%%.0f (ham %d, %s)\n",
			p + 1, items[0].value, parcels[p].soilRaw, statusName(items[0].status), items[1].value, statusName(items[1].status),
			items[2].value, statusName(items[2].status), items[3].value, parcels[p].rainRaw, statusName(items[3].status));
	}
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
	for (Parcel& parcel : parcels) parcel.dht.setup(parcel.pins.dht, DHTesp::DHT11);
	preferences.begin("limits");
	loadLimits();

	WiFi.mode(WIFI_AP);
	wifiReady = WiFi.softAP(WIFI_NAME, WIFI_PASSWORD, WIFI_CHANNEL);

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
		printReport();
	}
}
