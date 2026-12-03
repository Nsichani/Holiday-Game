# DE10-Nano gameplay smoke runs

An SSH terminal sent the same movement and fire key sequence to each theme and renderer, then sent X to exit. Each run lasted about six seconds. The game uses its regular time-seeded random spawning. Use the standalone rectangle benchmark for the matched comparison. Render calls per second count completed game render calls over the observed interval. The FPGA results include copying the completed frame to the HDMI scanout buffer.

| Backend | Theme | Rendered frames | Render calls/s | Mean render wall time |
|---|---|---:|---:|---:|
| CPU | Halloween | 193 | 32.59 | 4.182 ms |
| CPU | Christmas | 202 | 33.89 | 3.768 ms |
| CPU | Space | 225 | 33.78 | 5.336 ms |
| FPGA | Halloween | 80 | 13.87 | 62.104 ms |
| FPGA | Christmas | 111 | 18.73 | 43.368 ms |
| FPGA | Space | 89 | 15.22 | 55.739 ms |
