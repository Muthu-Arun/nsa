# Artemis Lunar South Pole Mission Planning Trade-Study Report

- **Analysis Epoch Window:** `2026-12-15 00:00 UTC` to `2027-01-13 12:43 UTC` (29.53 Earth days)
- **Solar Array Configuration:** `18.0 m²` Area, `30%` Efficiency, `1.10 kW` Base Load, `48.0 kWh` Battery
- **DTE Communication Clearance Mask:** `+0.25°` above local terrain horizon

## Multi-Site Comparison Matrix

| Landing Site | Lat / Lon | Elev (m) | Sunlight % | DTE Comm % | Joint Ops % | Mean Power (kW) | Max Darkness (hrs) | Min Battery SoC % | Score |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **de Gerlache Rim 1 (Massif Crest)** | `-88.87°, -71.3°` | `4270` | `100.0%` | `59.0%` | **`59.0%`** | `7.60` | `0.0` | `100.0%` | **`85.6`** |
| **Peak Near Shackleton** | `-88.80°, 121.7°` | `2821` | `91.3%` | `54.2%` | **`46.1%`** | `6.87` | `32.0` | `28.2%` | **`74.6`** |
| **Connecting Ridge (Shackleton-de Gerlache)** | `-89.37°, -136.7°` | `4455` | `80.3%` | `54.2%` | **`34.6%`** | `6.00` | `140.0` | `0.0%` | **`58.9`** |
| **Malapert Massif Summit** | `-86.03°, -0.5°` | `6532` | `57.3%` | `81.7%` | **`39.0%`** | `4.29` | `304.0` | `0.0%` | **`53.5`** |
| **Mons Mouton (Leibnitz Beta Plateau)** | `-84.68°, 32.8°` | `6370` | `50.6%` | `90.2%` | **`40.7%`** | `3.80` | `352.0` | `0.0%` | **`53.1`** |
| **Shackleton Crater Rim (Earthward Crest)** | `-89.33°, 5.6°` | `3826` | `72.5%` | `54.8%` | **`54.8%`** | `5.50` | `196.0` | `0.0%` | **`53.0`** |
| **Nobile Rim 1 (West Ridge)** | `-85.20°, 37.5°` | `6800` | `58.4%` | `68.3%` | **`26.7%`** | `4.33` | `284.0` | `0.0%` | **`49.6`** |
| **Haworth Crater North Rim** | `-87.45°, -13.4°` | `3589` | `51.7%` | `53.7%` | **`9.6%`** | `3.91` | `326.0` | `0.0%` | **`41.1`** |
| **Shackleton Interior Floor (PSR Reference)** | `-89.67°, 0.0°` | `-4150` | `0.0%` | `0.0%` | **`0.0%`** | `0.00` | `712.0` | `0.0%` | **`0.1`** |

## Recommended Primary Site & Golden Window

- **Top Ranked Site:** **de Gerlache Rim 1 (Massif Crest)** (Composite Score: `85.6/100`)
- **Longest Continuous Joint Operations Window (Sun + DTE):** `314.0 hours` (`2026-12-15 00:00 UTC` to `2026-12-28 00:00 UTC`)
