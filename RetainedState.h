#pragma once

#include <stdint.h>
#include <stdio.h>

#include "Aircraft.h"

struct RetainedAircraftState {
  String lastSeen;
  String lastFrom;
  String lastTo;
  String lastRouteKey;
  String lastAircraft;
  String lastIdentity;
  String lastAirline;
  String lastCategory;
  String lastType;
  String lastReg;
  String lastSource;
  double lastAltFt = 0;
  double lastBaroAltFt = NAN;
  double lastGsKt = 0;
  double lastVrateFpm = 0;
  bool lastHasGs = false;
  bool lastHasVrate = false;
};

static inline bool periodicRefreshDue(uint32_t interval, long now, long lastRefresh) {
  if (interval == 0 || now <= 0) return false;
  if (lastRefresh <= 0) return true;
  return now >= lastRefresh && (uint32_t)(now - lastRefresh) >= interval;
}

static inline bool routeReuseFresh(uint32_t interval, long now, long lastFetch) {
  if (now <= 0 || lastFetch <= 0 || now < lastFetch) return false;
  return (uint32_t)(now - lastFetch) < interval;
}

static inline void rememberLastSeen(
  RetainedAircraftState& state,
  const Plane& p,
  const String& source
) {
  state.lastSeen = p.airline.length() ? p.airline : p.callsign;
  state.lastAirline = p.airline;
  String key = routeKey(p);
  if (p.routeOk) {
    state.lastRouteKey = key;
    state.lastFrom = p.fromCode;
    state.lastTo = p.toCode;
  } else if (key != state.lastRouteKey) {
    state.lastRouteKey = "";
    state.lastFrom = "";
    state.lastTo = "";
  }
  state.lastAircraft = aircraftLabel(p);
  state.lastIdentity = aircraftIdentity(p);
  state.lastCategory = p.category;
  state.lastType = p.typeDesc;
  state.lastReg = p.reg;
  state.lastAltFt = p.altFt;
  state.lastBaroAltFt = p.baroAltFt;
  state.lastGsKt = p.gsKt;
  state.lastVrateFpm = p.vrateFpm;
  state.lastHasGs = p.hasGs;
  state.lastHasVrate = p.hasVrate;
  state.lastSource = source;
}

static inline String retainedMotionText(
  const RetainedAircraftState& state,
  HeightUnit height,
  SpeedUnit speed
) {
  Plane p;
  p.altFt = state.lastAltFt;
  p.baroAltFt = state.lastBaroAltFt;
  p.gsKt = state.lastGsKt;
  p.vrateFpm = state.lastVrateFpm;
  p.hasGs = state.lastHasGs;
  p.hasVrate = state.lastHasVrate;
  return motionText(p, height, speed);
}

static inline String displaySourceForResult(
  bool found,
  const String& currentSource,
  const RetainedAircraftState& retained
) {
  if (!found && retained.lastSource.length()) return retained.lastSource;
  return currentSource;
}

static inline bool applyRetainedRouteIfSame(Plane& p, const RetainedAircraftState& state) {
  if (p.routeOk || !state.lastRouteKey.length()) return false;
  if (routeKey(p) != state.lastRouteKey) return false;
  p.fromCode = state.lastFrom;
  p.toCode = state.lastTo;
  if (!p.airline.length()) p.airline = state.lastAirline;
  return p.fromCode.length() || p.toCode.length();
}

static inline String foundRenderSignature(const Plane& p, int lowBucket) {
  char sig[320];
  snprintf(sig, sizeof(sig), "A|%d|%s|%s|%s|%s|%s|%s|%s",
           lowBucket, p.category.c_str(), p.airline.c_str(), aircraftIdentity(p).c_str(),
           p.fromCode.c_str(), p.toCode.c_str(), aircraftLabel(p).c_str(), p.typeDesc.c_str());
  return String(sig);
}

static inline String emptyRenderSignature(const RetainedAircraftState& state, int lowBucket) {
  if (!state.lastAircraft.length()
      && !state.lastIdentity.length()
      && !state.lastSeen.length()) {
    char clearSig[16];
    snprintf(clearSig, sizeof(clearSig), "C|%d", lowBucket);
    return String(clearSig);
  }

  char sig[320];
  snprintf(sig, sizeof(sig), "A|%d|%s|%s|%s|%s|%s|%s|%s",
           lowBucket, state.lastCategory.c_str(), state.lastAirline.c_str(),
           state.lastIdentity.c_str(), state.lastFrom.c_str(), state.lastTo.c_str(),
           state.lastAircraft.c_str(), state.lastType.c_str());
  return String(sig);
}
