#include <cstdlib>
#include <iostream>
#include <string>

#include "../RetainedState.h"

#include "TestHelpers.h"

int main() {
  expectTrue("periodic refresh disabled", !periodicRefreshDue(0, 1000, 100));
  expectTrue("periodic refresh due without retained time", periodicRefreshDue(300, 1000, 0));
  expectTrue("periodic refresh waits for interval", !periodicRefreshDue(300, 1000, 800));
  expectTrue("periodic refresh due at interval", periodicRefreshDue(300, 1000, 700));

  expectTrue("route reuse needs clock", !routeReuseFresh(1800, 0, 100));
  expectTrue("route reuse needs fetch time", !routeReuseFresh(1800, 1000, 0));
  expectTrue("route reuse within window", routeReuseFresh(1800, 100 + 29 * 60, 100));
  expectTrue("route reuse expires", !routeReuseFresh(1800, 100 + 31 * 60, 100));
  expectTrue("route reuse ignores clock going back", !routeReuseFresh(1800, 50, 100));

  RetainedAircraftState state;
  Plane p = samplePlane();
  rememberLastSeen(state, p, "adsb.lol & adsb.im");
  expectEqual("last seen callsign", state.lastSeen, "DLH4JA");
  expectEqual("route key", state.lastRouteKey, "DLH4JA");
  expectEqual("identity", state.lastIdentity, "DLH4JA (D-AINZ)");
  expectEqual("retained motion reformats", retainedMotionText(state, HGT_METRIC, SPD_KPH), "10058 m  ...  climb.  ...  780 km/h");
  expectEqual("source", state.lastSource, "adsb.lol & adsb.im");

  RetainedAircraftState altitudeState;
  Plane offset = samplePlane();
  offset.altFt = 35100;
  offset.baroAltFt = 37000;
  rememberLastSeen(altitudeState, offset, "");
  expectEqual("retained flight level", retainedMotionText(altitudeState, HGT_FTFL, SPD_KTS), "FL370  ...  climb.  ...  421 kts");
  offset.baroAltFt = NAN;
  rememberLastSeen(altitudeState, offset, "");
  expectEqual("retained altitude without barometric", retainedMotionText(altitudeState, HGT_FTFL, SPD_KTS), "35100 ft  ...  climb.  ...  421 kts");

  Plane retained = samplePlane();
  retained.routeOk = false;
  retained.fromCode = "";
  retained.toCode = "";
  expectTrue("retained route applied", applyRetainedRouteIfSame(retained, state));
  expectEqual("retained from", retained.fromCode, "MUC");
  expectEqual("retained to", retained.toCode, "BUD");

  Plane other = retained;
  other.callsign = "OTHER";
  other.fromCode = "";
  other.toCode = "";
  expectTrue("other route not applied", !applyRetainedRouteIfSame(other, state));
  expectEqual("other route untouched", other.fromCode, "");

  RetainedAircraftState multiStopState = state;
  Plane multiStop = samplePlane();
  multiStop.routeMultiStop = true;
  rememberLastSeen(multiStopState, multiStop, "adsb.lol & adsb.im");
  expectEqual("multi-stop leg kept for empty sky", multiStopState.lastFrom + ">" + multiStopState.lastTo, "MUC>BUD");
  multiStop.routeOk = false;
  expectTrue("multi-stop leg not reused", !applyRetainedRouteIfSame(multiStop, multiStopState));

  expectEqual(
    "found signature",
    foundRenderSignature(p, 1),
    "A|1|A3|DLH4JA (D-AINZ)|MUC|BUD|A20N|Airbus A320neo");

  String aircraftSignature = foundRenderSignature(p, 1);
  Plane moved = p;
  moved.altFt = 35000;
  moved.slantKm = 22.0;
  moved.gsKt = 460;
  moved.vrateFpm = -1200;
  moved.hasGs = false;
  moved.hasVrate = false;
  expectEqual("telemetry does not change signature", foundRenderSignature(moved, 1), aircraftSignature);

  Plane replacement = moved;
  replacement.hex = "4CA123";
  expectEqual("hidden hex does not change signature", foundRenderSignature(replacement, 1), aircraftSignature);
  replacement.callsign = "OTHER";
  expectTrue("displayed identity changes signature", foundRenderSignature(replacement, 1) != aircraftSignature);

  expectEqual(
    "retained signature",
    emptyRenderSignature(state, 0),
    "A|0|A3|DLH4JA (D-AINZ)|MUC|BUD|A20N|Airbus A320neo");
  expectEqual(
    "live and retained signatures match",
    emptyRenderSignature(state, 1),
    aircraftSignature);

  state.lastAltFt = 35000;
  state.lastVrateFpm = -1200;
  state.lastGsKt = 460;
  expectEqual(
    "retained telemetry does not change signature",
    emptyRenderSignature(state, 1),
    aircraftSignature);

  RetainedAircraftState clearState;
  expectEqual("clear sky signature", emptyRenderSignature(clearState, 0), "C|0");

  expectEqual("live display source", displaySourceForResult(true, "adsb.lol", state), "adsb.lol");
  expectEqual("retained display source", displaySourceForResult(false, "adsb.lol", state), "adsb.lol & adsb.im");
  state.lastSource = "";
  expectEqual("clear sky source", displaySourceForResult(false, "adsb.lol", state), "adsb.lol");

  std::cout << "retained state tests passed\n";
  return 0;
}
