// Board/hardware configuration. Keep ALL pin + geometry assumptions here so the
// unverified GPIO map (from the project handoff) is changed in one place.
#pragma once

// ---------------- matrix geometry ----------------
#define MATRIX_ROWS 9
#define MATRIX_COLS 9
#define NUM_LEDS    81

// ---------------- GPIO map (PROVISIONAL — verify against your board!) ----------
// From the handoff; NOT electrically verified. Check boot/strapping pins.
namespace pins {
    // 9 row drive lines, 9 column sense lines
    static const int ROW[MATRIX_ROWS] = {1, 2, 4, 5, 6, 7, 8, 9, 10};
    static const int COL[MATRIX_COLS] = {11,12,13,14,15,16,17,18,21};
    static const int LED_DATA = 47;
}

// Scan polarity: rows driven LOW one at a time, columns read with pull-ups.
// A pressed key reads LOW on its column. Diode cathode -> ROW (see wiring).
#define MATRIX_ACTIVE_LOW   1
#define DEBOUNCE_MS         8
#define SCAN_INTERVAL_MS    2
#define RENDER_INTERVAL_MS  33     // ~30 fps LED refresh

// ---------------- LED ----------------
// LED WIRING is a GLOBAL compile switch, set in platformio.ini build_flags so
// every source file agrees (do NOT #define it here — it must be identical in
// all translation units):
//     -DUSE_LED_STRIP=1     continuous WS2812B strip; only every STRIP_STRIDE-th
//                           LED is under a button, the rest are PERMANENTLY
//                           EXCLUDED (never written -> always off).
//     -DUSE_LED_STRIP=0     one addressable LED per square (discrete, default).
//     -DSTRIP_STRIDE=2      100 LEDs / 3.2 ft ≈ 9.75mm pitch; x2 ≈ 19.5mm ≈ button pitch
//     -DSTRIP_ROW_SPAN=17   LEDs per row strip (9 buttons at locals 0,2..16 + 8 gaps)
//     -DSTRIP_TURN=0        LEDs between rows (0 = separate per-row strips jumpered)
//     -DSTRIP_SERPENTINE=0  0 = all row strips wired same direction; 1 = alternate
// Use the serial 'x' calibration to confirm which physical LED sits under A1.
#define LED_BRIGHTNESS      90     // global cap (0-255) — keep current in check!
#define LED_MAX_MILLIAMPS   4000   // soft current limit for the strip

// ---------------- defaults at power-on ----------------
#define DEFAULT_MODE        game::STANDARD
#define DEFAULT_OPPONENT    game::HUMAN_VS_HUMAN
#define DEFAULT_AI_LEVEL    5
