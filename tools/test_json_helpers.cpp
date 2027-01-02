#include <ArduinoJson.h>
#include <cstdlib>
#include <iostream>

#include "../JsonHelpers.h"

#include "TestHelpers.h"

int main() {
  JsonDocument doc;
  deserializeJson(doc, R"json({
    "trimmed": " NEAR1 ",
    "nullString": "null",
    "actualNull": null,
    "number": 12000,
    "negative": -100,
    "boolean": true,
    "ground": "ground"
  })json");

  expectEqual("json text trims strings", jsonText(doc["trimmed"]), "NEAR1");
  expectEqual("json text converts literal null to empty", jsonText(doc["nullString"]), "");
  expectEqual("json text converts actual null to empty", jsonText(doc["actualNull"]), "");
  expectTrue("altitude reads number", altFeet(doc["number"]) == 12000);
  expectTrue("altitude rejects ground string", isnan(altFeet(doc["ground"])));
  expectTrue("altitude rejects null", isnan(altFeet(doc["actualNull"])));
  expectTrue("altitude rejects missing", isnan(altFeet(doc["missing"])));
  expectTrue("altitude rejects boolean", isnan(altFeet(doc["boolean"])));
  expectTrue("altitude reads negative number", altFeet(doc["negative"]) == -100);

  std::cout << "json helper tests passed\n";
  return 0;
}
