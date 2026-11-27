# Super Simple Arduino Weather Web Server

Arduino + Ethernet shield serving temperature, humidity, dew point, heat index and (optionally) barometric pressure as a self-refreshing web page.

Instructable: [The Super Simple Arduino Weather Web Server](https://www.instructables.com/The-Super-Simple-Arduino-Weather-Web-Server/)
Author: Steve Spence, KK4HFJ — <https://kk4hfj.com/>

## Contents

| Path | What it is |
|---|---|
| `firmware/WeatherWebServer/WeatherWebServer.ino` | Cleaned-up sketch, same wiring. Compiles in CI (Uno, Mega). |
| `legacy/weather_web_server_2014.ino` | Step 4 sketch as published (DHT11 + BMP085/180), unchanged. |

## Hardware (unchanged)

| Part | Connection |
|---|---|
| Arduino Uno or Mega + W5100/W5500 Ethernet shield | stacked; shield uses D4, D10–D13 |
| DHT11 (or DHT22) | data D2, 10 kΩ pull-up to +5 V |
| BMP085 / BMP180, optional | SDA A4, SCL A5, +5 V (5 V-tolerant breakouts only) |

Libraries: Ethernet, DHT sensor library, Adafruit Unified Sensor, Adafruit BMP085 Library.

Set `DHTTYPE`, `USE_BMP`, `mac[]` and the fallback `ip` at the top of the sketch. The sketch now tries DHCP first, so on most home networks you don't need to pick an address. Check the serial monitor (9600) for the address it got.

## Review findings (published code)

| # | Issue | Effect | Fix |
|---|---|---|---|
| 1 | Heat index formula applied at every temperature | Rothfusz regression is only valid from ~80 °F; at 60 °F / 50 % it reports 82.5 °F, at 40 °F / 50 % it reports 124.5 °F | `dht.computeHeatIndex()`: Steadman below 80 °F, Rothfusz above, with the NWS adjustments |
| 2 | `while(1){}` in `setup()` if the BMP isn't found | Whole web server dead because one optional sensor is missing | Runs without pressure and says so on serial |
| 3 | BMP check runs before `while(!Serial)` | On a Leonardo the error message is lost | Order fixed; no serial wait (the server should run headless) |
| 4 | Sensors read on every pass of `loop()` | DHT11 read takes ~25 ms and should be ≥1 s apart; every request waits behind a read | Readings cached, refreshed every 2.5 s |
| 5 | Dew point / heat index computed from a failed (NaN) read | Page shows `nan` | Last good reading kept; `--` if never read |
| 6 | Client loop has no timeout | A client that connects and sends nothing hangs the server | 2 s timeout |
| 7 | Fixed IP only | Must match the router's subnet (192.168.254.x in the original) | DHCP with static fallback, `Ethernet.maintain()` |
| 8 | HTML strings in RAM; `%\t` tab printed into HTML | Uses ~300 bytes more RAM than needed | `F()` strings, simple table, viewport tag for phones |
| 9 | Step 1 says the shield uses A0/A1 | It doesn't (it uses D4, D10–D13) | README corrected |
| 10 | Pressure conversion constant `0.000295333727` | ~0.01 % high | `0.000295299830714` inHg per Pa |

## Exposing it to the internet

Port-forwarding an Arduino web server straight to the internet isn't a good idea in 2026 — it has no TLS or authentication. A safer option is a VPN or a reverse tunnel (WireGuard, Tailscale, Cloudflare Tunnel), or have the Arduino push readings to a server you already run (MQTT, n8n webhook) instead.

## License

MIT — see [LICENSE](LICENSE). Based on the Arduino Ethernet WebServer example and Adafruit's DHT example.
