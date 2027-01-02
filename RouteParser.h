#pragma once

#include <ArduinoJson.h>
#include <math.h>

#include "AdsbParser.h"
#include "Aircraft.h"
#include "JsonHelpers.h"

// How much one degree between the track and the leg's destination counts,
// in km of detour, when picking the current leg.
constexpr double TRACK_WEIGHT_KM_PER_DEG = 0.25;

static inline String airportCode(JsonObjectConst airport) {
  String code = jsonText(airport["iata"]);
  return code.length() ? code : jsonText(airport["icao"]);
}

// Angle (0-180) between the aircraft's track and the bearing to a point.
static inline double trackOffsetDeg(const Plane& p, double lat, double lon) {
  double lat1 = toRad(p.lat), lat2 = toRad(lat), dLon = toRad(lon - p.lon);
  double bearing = atan2(sin(dLon) * cos(lat2),
                         cos(lat1) * sin(lat2) - sin(lat1) * cos(lat2) * cos(dLon));
  return fabs(remainder(p.trackDeg - bearing * 180.0 / M_PI, 360.0));
}

// Narrows a multi-stop route to the leg with the smallest detour through the
// aircraft's position. The track separates legs that position cannot, such as
// the two directions of a round trip; without it, the earliest leg wins a tie.
// Close to a stop, a turning aircraft can briefly match the wrong leg.
// Leaves from/to unchanged if any airport lacks coordinates.
static inline void selectCurrentLeg(JsonArrayConst airports, const Plane& p, size_t& from, size_t& to) {
  for (JsonObjectConst airport : airports) {
    if (!airport["lat"].is<double>() || !airport["lon"].is<double>()) return;
  }

  double bestScore = INFINITY;
  for (size_t i = 0; i + 1 < airports.size(); i++) {
    JsonObjectConst a = airports[i], b = airports[i + 1];
    if (airportCode(a) == airportCode(b)) continue;
    double aLat = a["lat"], aLon = a["lon"], bLat = b["lat"], bLon = b["lon"];
    double score = haversineKm(aLat, aLon, p.lat, p.lon)
                 + haversineKm(p.lat, p.lon, bLat, bLon)
                 - haversineKm(aLat, aLon, bLat, bLon);
    if (p.hasTrack) score += TRACK_WEIGHT_KM_PER_DEG * trackOffsetDeg(p, bLat, bLon);
    if (score >= bestScore) continue;
    bestScore = score;
    from = i;
    to = i + 1;
  }
}

static inline void applyRouteResponse(const JsonDocument& doc, Plane& p) {
  p.routeOk = false;
  p.routeMultiStop = false;
  p.fromCode = "";
  p.toCode = "";

  JsonObjectConst route = doc[0];
  if (route.isNull()) return;

  if (route["plausible"].is<bool>() && !route["plausible"].as<bool>()) return;

  JsonArrayConst airports = route["_airports"].as<JsonArrayConst>();
  if (airports.size() < 2) return;

  size_t from = 0, to = airports.size() - 1;
  p.routeMultiStop = airports.size() > 2;
  if (p.routeMultiStop) selectCurrentLeg(airports, p, from, to);

  String fromCode = airportCode(airports[from]);
  String toCode = airportCode(airports[to]);
  if (fromCode == toCode) return;   // never show an airport to itself
  p.fromCode = fromCode;
  p.toCode = toCode;
  p.routeOk = true;
}
