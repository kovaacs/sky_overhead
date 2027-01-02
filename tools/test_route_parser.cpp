#include <ArduinoJson.h>
#include <cstdlib>
#include <iostream>

#include "../RouteParser.h"

#include "TestHelpers.h"

static const char* BER = R"({"iata":"BER","icao":"EDDB","lat":52.3667,"lon":13.5033})";
static const char* CGN = R"({"iata":"CGN","icao":"EDDK","lat":50.8659,"lon":7.1427})";
static const char* SYD = R"({"iata":"SYD","icao":"YSSY","lat":-33.9461,"lon":151.1772})";
static const char* SIN = R"({"iata":"SIN","icao":"WSSS","lat":1.3502,"lon":103.9940})";
static const char* LHR = R"({"iata":"LHR","icao":"EGLL","lat":51.4706,"lon":-0.4619})";
static const char* FRA = R"({"iata":"FRA","icao":"EDDF","lat":50.0333,"lon":8.5706})";
static const char* PMI = R"({"iata":"PMI","icao":"LEPA","lat":39.5517,"lon":2.7388})";
static const char* STR = R"({"iata":"STR","icao":"EDDS","lat":48.6899,"lon":9.2220})";
static const char* SOUTH = R"({"iata":"SSS","lat":50,"lon":10})";
static const char* NORTH = R"({"iata":"NNN","lat":52,"lon":10})";
static const char* BER_NO_POS = R"({"iata":"BER","icao":"EDDB"})";
static const char* CGN_NO_POS = R"({"iata":"CGN","icao":"EDDK"})";

constexpr double NO_TRACK = -1;

static Plane routeAt(std::initializer_list<const char*> airports, double lat, double lon, double track) {
  std::string json = R"([{"callsign":"TEST1","airline_code":"TST","plausible":true,"_airports":[)";
  for (const char* airport : airports) {
    if (json.back() != '[') json += ',';
    json += airport;
  }
  json += "]}]";
  JsonDocument doc;
  expectTrue("fixture parses", !deserializeJson(doc, json));

  Plane p;
  p.lat = lat;
  p.lon = lon;
  p.hasTrack = track != NO_TRACK;
  if (p.hasTrack) p.trackDeg = track;
  applyRouteResponse(doc, p);
  return p;
}

static void expectLeg(const char* name, const Plane& p, const std::string& expected) {
  expectEqual(name, p.fromCode + ">" + p.toCode, expected);
  expectTrue(name, p.routeOk);
}

static void expectNoRoute(const char* name, const Plane& p) {
  expectEqual(name, p.fromCode + ">" + p.toCode, ">");
  expectTrue(name, !p.routeOk);
}

int main() {
  // Same shape as a live adsb.im response: airline_code, no airline object.
  JsonDocument doc;
  deserializeJson(doc, R"json([{
    "_airport_codes_iata": "MUC-LHBP",
    "_airports": [
      {"location": "Munich", "iata": "MUC", "icao": "EDDM", "lat": 48.3538, "lon": 11.7861},
      {"location": "Budapest", "iata": "", "icao": "LHBP", "lat": 47.4369, "lon": 19.2556}
    ],
    "airline_code": "DLH",
    "airport_codes": "EDDM-LHBP",
    "callsign": "DLH4JA",
    "number": "4JA",
    "plausible": true
  }])json");

  Plane p;
  applyRouteResponse(doc, p);
  expectEqual("from iata", p.fromCode, "MUC");
  expectEqual("to icao fallback", p.toCode, "LHBP");
  expectTrue("route ok", p.routeOk);
  expectTrue("two airports are not multi-stop", !p.routeMultiStop);

  JsonDocument implausible;
  deserializeJson(implausible, R"json([{
    "airline_code": "unknown",
    "plausible": false,
    "_airports": [
      {"location": "Ignore", "iata": "AAA"},
      {"location": "Ignore", "iata": "BBB"}
    ]
  }])json");
  Plane bad;
  bad.fromCode = "OLD";
  bad.toCode = "OLD";
  bad.routeOk = true;
  applyRouteResponse(implausible, bad);
  expectTrue("implausible route ignored", !bad.routeOk);
  expectEqual("implausible clears stale from", bad.fromCode, "");
  expectEqual("implausible clears stale to", bad.toCode, "");

  // Two airports: position, track and coordinates do not matter.
  expectLeg("two airports ignore track", routeAt({BER, CGN}, 52.0, 11.5, 70), "BER>CGN");
  expectLeg("two airports without coordinates", routeAt({BER_NO_POS, CGN_NO_POS}, 52.0, 11.5, 70), "BER>CGN");
  expectNoRoute("airport to itself", routeAt({BER, BER}, 52.4, 13.0, 250));

  // Round trip: only the track tells the two directions apart.
  Plane outbound = routeAt({BER, CGN, BER}, 52.0, 11.5, 250);
  expectLeg("round trip outbound", outbound, "BER>CGN");
  expectTrue("round trip is multi-stop", outbound.routeMultiStop);
  expectLeg("round trip inbound", routeAt({BER, CGN, BER}, 52.0, 11.5, 70), "CGN>BER");
  expectLeg("round trip without track", routeAt({BER, CGN, BER}, 52.0, 11.5, NO_TRACK), "BER>CGN");
  expectNoRoute("round trip without coordinates", routeAt({BER_NO_POS, CGN_NO_POS, BER_NO_POS}, 52.0, 11.5, 250));
  expectLeg("repeated airport is not a leg", routeAt({BER, BER, CGN}, 52.3, 13.4, 250), "BER>CGN");

  // The track is compared across north in both directions.
  expectLeg("track just east of north", routeAt({SOUTH, NORTH, SOUTH}, 51, 10.01, 1), "SSS>NNN");
  expectLeg("track just west of north", routeAt({SOUTH, NORTH, SOUTH}, 51, 9.99, 359), "SSS>NNN");
  expectLeg("track south", routeAt({NORTH, SOUTH, NORTH}, 51, 10.01, 181), "NNN>SSS");

  // Three airports: position picks the leg, with or without a track.
  expectLeg("first leg", routeAt({SYD, SIN, LHR}, -20, 133, 310), "SYD>SIN");
  expectLeg("second leg", routeAt({SYD, SIN, LHR}, 48, 15, 290), "SIN>LHR");
  expectLeg("first leg without track", routeAt({SYD, SIN, LHR}, -20, 133, NO_TRACK), "SYD>SIN");
  expectLeg("second leg without track", routeAt({SYD, SIN, LHR}, 48, 15, NO_TRACK), "SIN>LHR");
  expectLeg("partly missing coordinates show the whole route",
            routeAt({BER_NO_POS, CGN, LHR}, 51, 5, 280), "BER>LHR");

  // Legs that run close together: a northbound aircraft slightly nearer the
  // southbound leg is still northbound.
  expectLeg("track outweighs a small detour", routeAt({FRA, PMI, STR}, 47.0, 6.8, 40), "PMI>STR");
  expectLeg("close legs without track", routeAt({FRA, PMI, STR}, 47.0, 6.8, NO_TRACK), "FRA>PMI");

  std::cout << "route parser tests passed\n";
  return 0;
}
