// WeatherWebServer - DHT11/DHT22 + optional BMP085/BMP180 on a W5100/W5500 Ethernet shield
// Steve Spence (KK4HFJ) - https://kk4hfj.com/
// 2026 cleanup of the Instructable "The Super Simple Arduino Weather Web Server".
// Same wiring as the original; see README.md for the review notes.
//
//   DHT data -> D2 (10k pull-up to +5 V)
//   BMP085/BMP180 -> SDA A4, SCL A5 (optional)
//   Ethernet shield uses D4 (SD CS), D10 (W5x00 CS), D11-D13 (SPI)

#include <SPI.h>
#include <Ethernet.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_BMP085.h>

// ---- user settings ----------------------------------------------------
#define DHTTYPE DHT11                 // DHT11, DHT22 or DHT21
#define USE_BMP 1                     // 0 if no pressure sensor
byte mac[] = { 0x90, 0xA2, 0xDA, 0x00, 0x23, 0x36 };  // from the sticker on your shield
IPAddress ip(192, 168, 254, 177);     // fallback static address if DHCP fails
const float SEA_LEVEL_PA = 101550;    // local sea-level pressure for the altitude estimate
const uint32_t READ_EVERY_MS = 2500;  // DHT11 needs >= 1 s, DHT22 >= 2 s between reads
// -------------------------------------------------------------------------

const uint8_t DHTPIN = 2;
DHT dht(DHTPIN, DHTTYPE);
EthernetServer server(80);
#if USE_BMP
Adafruit_BMP085 bmp;
bool haveBmp = false;
#endif

// Latest readings, refreshed on a timer so web requests never wait on the sensor
float tempC = NAN, humidity = NAN, pressInHg = NAN, altFt = NAN;
uint32_t lastRead = 0;

double dewPointC(double c, double rh) {      // Magnus formula, +/-0.4 C for 0-60 C
  const double a = 17.271, b = 237.7;
  double g = (a * c) / (b + c) + log(rh / 100.0);
  return (b * g) / (a - g);
}

float cToF(float c) { return c * 1.8 + 32.0; }

void readSensors() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)) { humidity = h; tempC = t; }
  else Serial.println(F("DHT read failed"));
#if USE_BMP
  if (haveBmp) {
    pressInHg = bmp.readPressure() * 0.000295299830714;   // Pa -> inHg
    altFt = bmp.readAltitude(SEA_LEVEL_PA) * 3.28084;
  }
#endif
}

void row(EthernetClient &c, const __FlashStringHelper *label, float v, uint8_t dec, const __FlashStringHelper *unit) {
  c.print(F("<tr><td>")); c.print(label); c.print(F("</td><td>"));
  if (isnan(v)) c.print(F("--")); else c.print(v, dec);
  c.print(unit); c.println(F("</td></tr>"));
}

void sendPage(EthernetClient &c) {
  c.println(F("HTTP/1.1 200 OK"));
  c.println(F("Content-Type: text/html; charset=utf-8"));
  c.println(F("Connection: close"));
  c.println(F("Refresh: 5"));
  c.println();
  c.println(F("<!DOCTYPE html><html><head><meta name=viewport content='width=device-width'>"
              "<title>Weather</title><style>body{font-family:sans-serif}td{padding:4px 12px;font-size:1.4em}</style>"
              "</head><body><table>"));
  float tF = isnan(tempC) ? NAN : cToF(tempC);
  row(c, F("Temperature"), tF, 1, F(" &deg;F"));
  row(c, F("Humidity"), humidity, 0, F(" %"));
  if (!isnan(tempC)) {
    row(c, F("Dew point"), cToF(dewPointC(tempC, humidity)), 1, F(" &deg;F"));
    // Library uses Rothfusz from 80 F up and the simpler Steadman formula below, as NWS does
    row(c, F("Heat index"), dht.computeHeatIndex(tF, humidity, true), 1, F(" &deg;F"));
  }
#if USE_BMP
  if (haveBmp) {
    row(c, F("Pressure"), pressInHg, 2, F(" inHg"));
    row(c, F("Altitude (est.)"), altFt, 0, F(" ft"));
  }
#endif
  c.println(F("</table></body></html>"));
}

void setup() {
  Serial.begin(9600);
  dht.begin();
#if USE_BMP
  haveBmp = bmp.begin();
  if (!haveBmp) Serial.println(F("No BMP085/180 found - continuing without pressure"));
#endif
  if (Ethernet.begin(mac, 8000, 2000) == 0) {   // try DHCP first
    Ethernet.begin(mac, ip);
  }
  server.begin();
  Serial.print(F("server is at "));
  Serial.println(Ethernet.localIP());
  readSensors();
  lastRead = millis();
}

void loop() {
  if (millis() - lastRead >= READ_EVERY_MS) {
    lastRead = millis();
    readSensors();
  }
  Ethernet.maintain();   // renews the DHCP lease

  EthernetClient client = server.available();
  if (!client) return;
  bool blank = true;
  uint32_t start = millis();
  while (client.connected() && millis() - start < 2000) {   // don't hang on a client that never finishes
    if (!client.available()) continue;
    char c = client.read();
    if (c == '\n' && blank) { sendPage(client); break; }
    if (c == '\n') blank = true;
    else if (c != '\r') blank = false;
  }
  delay(1);
  client.stop();
}
