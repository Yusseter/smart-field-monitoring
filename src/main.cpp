#include <Arduino.h>
#include <DHTesp.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <WebServer.h>
#include <WiFi.h>

#include "config.h"
#include "threshold.h"

extern const char INDEX_HTML[] asm("_binary_web_index_html_start");

const int MEASUREMENT_COUNT = 4;
const size_t PENDING_LIMIT = 8192;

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

unsigned long lastPageMs = 0;
bool pageSeen = false;
String pending;  // Sayfaya henüz ulaşmamış ölçümler.
bool sdReady = false;
unsigned long lastSdTryMs = 0;
size_t logSize = 0;
bool bootLogged = false;
bool clockLogged = false;
uint32_t clockUptime = 0;  // Sayfanın saati bildirdiği an; clockEpoch 0 ise saat bilinmiyor.
uint32_t clockEpoch = 0;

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
	return json + "],\"log\":{\"ready\":" + (sdReady ? "true" : "false") + ",\"size\":" + String(logSize) + "}}";
}

bool pageConnected() {
	return pageSeen && millis() - lastPageMs < PAGE_TIMEOUT_MS;
}

void startSd() {
	lastSdTryMs = millis();
	if (SD_PINS.cs < 0) return;
	SD.end();
	SPI.begin(SD_PINS.sck, SD_PINS.miso, SD_PINS.mosi, SD_PINS.cs);
	sdReady = SD.begin(SD_PINS.cs);
	if (!sdReady) return;
	File file = SD.open(LOG_PATH);
	logSize = file ? file.size() : 0;
}

// Dosya biçimi: "acilis" yeni bir açılışı başlatır, "saat,<çalışma sn>,<epoch>" o açılışın saatini verir,
// diğer satırlar "<çalışma sn>,<parsel 1'in 4 değeri>,<parsel 2'nin 4 değeri>" biçimindedir.
// Dosya kendiliğinden küçülmez; günde yaklaşık 2 MB büyür, dolarsa karttan elle silinir.
void saveLog() {
	if (!sdReady) return;
	String text;
	// Baştaki satır sonu, elektrik kesilirken yarım kalmış bir satırı kapatır.
	if (!bootLogged) text += "\nacilis\n";
	if (!clockLogged && clockEpoch) text += "saat," + String(clockUptime) + "," + String(clockEpoch) + "\n";
	text += pending;
	if (text.length() == 0) return;

	File file = SD.open(LOG_PATH, FILE_APPEND);
	if (file) {
		file.print(text);
		file.close();
	}
	// Yazma önbelleğe alındığı için başarıyı print değil, dosyanın yeni boyutu gösterir.
	File saved = SD.open(LOG_PATH);
	if (!saved || saved.size() != logSize + text.length()) {
		sdReady = false;
		return;
	}
	logSize = saved.size();
	bootLogged = true;
	clockLogged = clockEpoch != 0;
	pending = "";
}

void logMeasurement() {
	pending += String(millis() / 1000);
	for (const Parcel& parcel : parcels) {
		for (const Measurement& item : parcel.measurements) {
			pending += "," + (isnan(item.value) ? String() : String(item.value, 1));
		}
	}
	pending += "\n";
	while (pending.length() > PENDING_LIMIT) pending.remove(0, pending.indexOf('\n') + 1);

	if (!sdReady && millis() - lastSdTryMs >= SD_RETRY_MS) startSd();
	if (!pageConnected()) saveLog();
}

void handleData() {
	if (!pageConnected()) saveLog();
	pending = "";
	pageSeen = true;
	lastPageMs = millis();
	uint32_t now = strtoul(server.arg("now").c_str(), nullptr, 10);
	if (!clockEpoch && now > 1700000000) {
		clockUptime = millis() / 1000;
		clockEpoch = now;
		if (bootLogged) saveLog();
	}
	server.send(200, "application/json", dataJson());
}

void handleRecords() {
	File file;
	if (sdReady) file = SD.open(LOG_PATH);
	if (!file) return server.send(404, "text/plain", "Kayit yok");
	server.streamFile(file, "text/csv");
	// Uzun bir aktarım bağlantı kopması sayılmasın.
	lastPageMs = millis();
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
	Serial.printf("SD kart: %s, kayit dosyasi: %u bayt, sayfa: %s\n", sdReady ? "hazir" : "OKUNAMADI",
		(unsigned)logSize, pageConnected() ? "bagli" : "bagli degil");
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
	startSd();

	WiFi.mode(WIFI_AP);
	wifiReady = WiFi.softAP(WIFI_NAME, WIFI_PASSWORD, WIFI_CHANNEL);

	server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", INDEX_HTML); });
	server.on("/api/data", HTTP_GET, handleData);
	server.on("/api/records", HTTP_GET, handleRecords);
	server.on("/api/limits", HTTP_POST, handleLimits);
	server.begin();
}

void loop() {
	server.handleClient();
	if (lastMeasureMs == 0 || millis() - lastMeasureMs >= MEASURE_INTERVAL_MS) {
		lastMeasureMs = millis();
		measure();
		logMeasurement();
		printReport();
	}
}
