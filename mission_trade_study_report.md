# Artemis Lunar South Pole Mission Planning Trade-Study Report

- **Analysis Epoch Window:** `2026-12-15 00:00 UTC` to `2027-01-13 12:43 UTC` (29.53 Earth days)
- **Solar Array Configuration:** `18.0 m²` Area, `30%` Efficiency, `1.10 kW` Base Load, `48.0 kWh` Battery
- **DTE Communication Clearance Mask:** `+0.25°` above local terrain horizon

## Multi-Site Comparison Matrix

| Landing Site | Lat / Lon | Elev (m) | Sunlight % | DTE Comm % | Joint Ops % | Mean Power (kW) | Max Darkness (hrs) | Min Battery SoC % | Score |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **Peak Near Shackleton** | `-88.81°, 123.7°` | `1644` | `100.0%` | `56.5%` | **`56.5%`** | `7.56` | `0.0` | `100.0%` | **`84.8`** |
| **de Gerlache Rim 1 (Massif Crest)** | `-88.67°, -68.2°` | `1808` | `100.0%` | `56.2%` | **`56.2%`** | `7.60` | `0.0` | `100.0%` | **`84.7`** |
| **Connecting Ridge (Shackleton-de Gerlache)** | `-89.44°, -137.5°` | `1953` | `100.0%` | `51.7%` | **`51.7%`** | `7.60` | `0.0` | `100.0%` | **`83.1`** |
| **Shackleton Crater Rim (Poleward Crest)** | `-89.78°, -156.3°` | `1726` | `100.0%` | `49.2%` | **`49.2%`** | `7.60` | `0.0` | `100.0%` | **`82.2`** |
| **Malapert Massif Summit** | `-85.99°, 2.1°` | `5168` | `91.6%` | `75.6%` | **`67.1%`** | `6.65` | `60.0` | `0.0%` | **`78.2`** |
| **Haworth Crater Rim Crest** | `-86.88°, -18.9°` | `1689` | `79.2%` | `61.8%` | **`48.0%`** | `5.45` | `62.0` | `0.0%` | **`68.2`** |
| **Nobile Rim 1 (West Highland Crest)** | `-85.23°, 36.6°` | `6792` | `71.3%` | `73.6%` | **`44.9%`** | `5.33` | `204.0` | `0.0%` | **`58.9`** |
| **Mons Mouton (Leibnitz Beta Plateau)** | `-84.83°, 34.2°` | `6053` | `54.8%` | `86.2%` | **`41.0%`** | `4.14` | `322.0` | `0.0%` | **`53.8`** |
| **Shackleton Interior Floor (PSR Reference)** | `-89.63°, 118.9°` | `-2836` | `0.0%` | `0.0%` | **`0.0%`** | `0.00` | `712.0` | `0.0%` | **`0.1`** |

## Recommended Primary Site & Golden Window

- **Top Ranked Site:** **Peak Near Shackleton** (Composite Score: `84.8/100`)
- **Longest Continuous Joint Operations Window (Sun + DTE):** `314.0 hours` (`2026-12-15 00:00 UTC` to `2026-12-28 00:00 UTC`)
