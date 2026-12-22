#pragma once

#include <cmath>
#include <cstdint>

enum class Status { Normal, Low, High, Fault };

// Tek bir okuma alarm vermesin diye değer art arda bu kadar kez sınırın dışında kalmalı.
const uint8_t ALARM_READINGS = 2;

struct Measurement {
	const char* name;
	float min;
	float max;
	float hysteresis;  // Alarmın kapanması için değerin sınırdan içeri girmesi gereken pay.
	bool upperOnly;
	float value = NAN;
	Status status = Status::Normal;
	uint8_t outsideCount = 0;

	Measurement(const char* name, float min, float max, float hysteresis, bool upperOnly = false)
		: name(name), min(min), max(max), hysteresis(hysteresis), upperOnly(upperOnly) {}

	void update(float reading) {
		value = reading;
		if (std::isnan(reading)) {
			status = Status::Fault;
			outsideCount = 0;
			return;
		}
		if (status == Status::Fault) status = Status::Normal;

		Status side = Status::Normal;
		if (reading > max) side = Status::High;
		else if (!upperOnly && reading < min) side = Status::Low;

		if (side == Status::Normal) {
			outsideCount = 0;
			if (status == Status::High && reading <= max - hysteresis) status = Status::Normal;
			if (status == Status::Low && reading >= min + hysteresis) status = Status::Normal;
		} else if (side != status && ++outsideCount >= ALARM_READINGS) {
			status = side;
			outsideCount = 0;
		}
	}

	// Aralık iki paydan dar olursa alarm hiç kapanamaz.
	bool setLimits(float newMin, float newMax) {
		if (!std::isfinite(newMin) || !std::isfinite(newMax)) return false;
		if (newMax - newMin <= 2 * hysteresis) return false;
		min = newMin;
		max = newMax;
		return true;
	}
};

inline float toPercent(int raw, int rawAtZero, int rawAtHundred) {
	float percent = 100.0f * (raw - rawAtZero) / (rawAtHundred - rawAtZero);
	return percent < 0 ? 0 : percent > 100 ? 100 : percent;
}
