#pragma once

#include <ArduinoJson.h>

#include "Aircraft.h"

static inline double altFeet(JsonVariantConst v) {
  return v.is<double>() ? v.as<double>() : NAN;
}

static inline String jsonText(JsonVariantConst v) {
  if (v.isNull()) return "";
  const char* raw = v.as<const char*>();
  if (!raw) return "";
  String s = trimCopy(raw);
  return s == "null" ? "" : s;
}
