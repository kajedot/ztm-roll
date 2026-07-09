#include <vector>

struct DepartureInfo {
  String nr;
  String direction;
  int time;
};
std::vector<DepartureInfo> departureList;

#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "certs.h"

#include <Ticker.h>

/// SCREEN ///
#include <Adafruit_GFX.h>
#include <Adafruit_NeoMatrix.h>
#include <Adafruit_NeoPixel.h>
#include <Fonts/TomThumb.h>
///

/// SCREEN ///
#ifndef PSTR
 #define PSTR // Make Arduino Due happy
#endif
#define MATRIX_PIN D5
///

#ifndef STASSID
#define STASSID "<YOUR SSID>"
#define STAPSK "<YOUR PASSWORD>"
#endif

const char* ssid = STASSID;
const char* password = STAPSK;

//X509List cert(r13_Root_CA);

Ticker httpsTask;
Ticker matrixTask;

WiFiClientSecure client;
X509List cert(r13_Root_CA);


time_t parseUtcIso8601(const char* iso) {
    struct tm t = {0};

    // Expected format: YYYY-MM-DDTHH:MM:SSZ
    // Example: "2026-04-16T22:23:00Z"
    sscanf(iso, "%4d-%2d-%2dT%2d:%2d:%2dZ",
           &t.tm_year,
           &t.tm_mon,
           &t.tm_mday,
           &t.tm_hour,
           &t.tm_min,
           &t.tm_sec);

    t.tm_year -= 1900;  // struct tm years since 1900
    t.tm_mon  -= 1;     // struct tm months 0–11

    // mktime normally assumes local time.
    // Force UTC by clearing timezone offset if supported.
    setenv("TZ", "UTC0", 1);
    tzset();

    return mktime(&t);
}

/// SCREEN ///
Adafruit_NeoMatrix matrix = Adafruit_NeoMatrix(32, 8, MATRIX_PIN,
  NEO_MATRIX_BOTTOM     + NEO_MATRIX_RIGHT +
  NEO_MATRIX_COLUMNS + NEO_MATRIX_ZIGZAG,
  NEO_GRB            + NEO_KHZ800);
///

String lineToPrint = "";

bool performHttpsReq = false;
bool performMatrixUpdate = false;

String toAscii(String input) {
    String out = input;

    out.replace("ą", "a");
    out.replace("ć", "c");
    out.replace("ę", "e");
    out.replace("ł", "l");
    out.replace("ń", "n");
    out.replace("ó", "o");
    out.replace("ś", "s");
    out.replace("ź", "z");
    out.replace("ż", "z");

    out.replace("Ą", "A");
    out.replace("Ć", "C");
    out.replace("Ę", "E");
    out.replace("Ł", "L");
    out.replace("Ń", "N");
    out.replace("Ó", "O");
    out.replace("Ś", "S");
    out.replace("Ź", "Z");
    out.replace("Ż", "Z");

    return out;
}

int countDigits(int in){
  int count=0;
  in = abs(in);
  if (in == 0){
    return 1;
  } else {
    while (in>0){
      in /=10;
      count++;
    }
  }
  return count;
}

void httpsTaskCallback() {
  performHttpsReq = true;

  return;
}

void matrixTaskCallback() {
  performMatrixUpdate = true;

  return;
}

std::vector<DepartureInfo> fetchDepartures(){
  const char* departureHost = "ckan2.multimediagdansk.pl";
  Serial.print("Connecting to ");
  Serial.println(departureHost);

  client.setTrustAnchors(&cert);

  if (!client.connect(departureHost, 443)) {
    Serial.println("Connection failed");
  }

  String url = "/departures?stopId=1479";
  Serial.print("Requesting URL: ");
  Serial.println(url);

  client.print(String("GET ") + url + " HTTP/1.1\r\n" + "Host: " + departureHost + "\r\n" + "User-Agent: BuildFailureDetectorESP8266\r\n" + "Connection: close\r\n\r\n");

  Serial.println("Request sent");
  while (client.available()) {
    String line = client.readStringUntil('\n');
    Serial.println(line);
    if (line == "\r") {
      Serial.println("Headers received");
      break;
    }
  } 
  
  String line = "";
  String foundLine = "";

  line = client.readStringUntil('\n');

  if (line.startsWith("{\"lastUpdate\"")) {
    foundLine = line;
  }

  Serial.println(foundLine);
  

  JsonDocument jsonDoc;
  deserializeJson(jsonDoc, foundLine);
  JsonArray departures = jsonDoc["departures"];

  std::vector<DepartureInfo> departureListLocal;

  for (JsonVariant item : departures) {
    DepartureInfo di;

    di.nr = toAscii(item["routeShortName"].as<String>());
    di.direction = toAscii(item["headsign"].as<String>());
    time_t estimatedTime = parseUtcIso8601(item["estimatedTime"]);
    di.time = difftime(estimatedTime, time(nullptr))/60;


    if (di.time < 50) {
      departureListLocal.push_back(di);
    }
  }

  for (const DepartureInfo& item : departureListLocal) {
    Serial.print(item.nr);
    Serial.print(item.direction);
    Serial.print(item.time);
    Serial.println();
  }

  return departureListLocal;
}

void startDeparturesReq() {
  Serial.println("startDeparturesReq");
  departureList = fetchDepartures();

  // for (const DepartureInfo& item : departureList) {
  //   Serial.print(item.nr);
  //   Serial.print(item.direction);
  //   Serial.print(item.time);
  // }
  return;
}

int x_pos = matrix.width();
void updateMatrix() { 

    int lineSize = 0;

    for (const DepartureInfo& item : departureList) {
      lineSize = lineSize + item.nr.length() + item.direction.length() + countDigits(item.time);
    }

    matrix.setTextColor(matrix.Color(255, 0, 0));
    matrix.fillScreen(0);
    matrix.setCursor(x_pos, 6);
    signed int scrollLen = -(matrix.width()+lineSize*5);

    if(--x_pos < scrollLen) {
      x_pos = matrix.width();
    }

    for (const DepartureInfo& item : departureList) {
      matrix.setTextColor(matrix.Color(100, 100, 100));
      matrix.print(item.nr);
      matrix.print(" ");
      matrix.setTextColor(matrix.Color(94, 88, 31));
      matrix.print(item.direction);
      matrix.setTextColor(matrix.Color(41, 36, 122));
      matrix.print(" za ");
      matrix.setTextColor(matrix.Color(36, 81, 30));
      matrix.print(item.time);
      matrix.print("min ");
    }
    matrix.show();
}

void debugMatrix(String line) {
  matrix.fillScreen(0);
  matrix.setCursor(0, 6);
  matrix.print(line);
  matrix.show();

}

void setup() {
  matrix.begin();
  matrix.setTextWrap(false);
  matrix.setBrightness(30);
  matrix.setFont(&TomThumb);
  debugMatrix("setup...");

  Serial.begin(115200);
  
  debugMatrix("WiFi setup");
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.println("WiFi connected");
  debugMatrix("WiFi ok");
  Serial.println(WiFi.localIP());

  // Set time via NTP, as required for x.509 validation
  configTime(3 * 3600, 0, "pool.ntp.org", "time.nist.gov");

  Serial.print("Waiting for NTP time sync: ");
  debugMatrix("NTP setup");
  time_t now = time(nullptr);
  while (now < 8 * 3600 * 2) {
    delay(500);
    Serial.print(".");
    now = time(nullptr);
  }
  Serial.println("");
  struct tm timeinfo;
  gmtime_r(&now, &timeinfo);
  Serial.print("Current time: ");
  Serial.print(asctime(&timeinfo));
  debugMatrix(asctime(&timeinfo));

  httpsTaskCallback();
  httpsTask.attach(60, httpsTaskCallback);
  matrixTask.attach(0.04, matrixTaskCallback);
}

void loop() {
  if (performHttpsReq){
    performHttpsReq = false;
    startDeparturesReq();
  }

  if (performMatrixUpdate){
    performMatrixUpdate = false;
    updateMatrix();
  }
}
