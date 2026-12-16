// DUSHI - Team Dushi's first PocketOS app. Aruba flag colours, a Papiamento
// word of the moment, and a button that plays a small tambu rhythm.
#if POCKET_OS_APP_DUSHI
#include "settings.h"

constexpr uint16_t DUSHI_ACCENT = 0xFFE0;
static int DUSHI_TAPS = 0;
static int DUSHI_WORD = 0;
static float DUSHI_PRESS = 0.0f;

static const char* const DUSHI_WORDS[][2] = {
    {"Bon Bini", "Welkom"}, {"Dushi", "Lief, lekker, fijn"},
    {"Danki", "Dank je"}, {"Con ta bai?", "Hoe gaat het?"},
    {"Mi ta bon", "Het gaat goed"}, {"Ayo", "Doei"},
    {"Pasaat", "Passaatwind"}, {"Bon dia", "Goedemorgen"},
};
constexpr int DUSHI_WORD_COUNT = sizeof(DUSHI_WORDS) / sizeof(DUSHI_WORDS[0]);

constexpr uint32_t DUSHI_RATE = 16000;
constexpr size_t DUSHI_FRAMES = DUSHI_RATE * 9 / 10;
static int16_t DUSHI_TUNE[DUSHI_FRAMES];
static bool DUSHI_TUNE_READY = false;

// Small calypso-style phrase: square-ish tones with a quick decay, no libm.
static void dushi_make_tune() {
    static const uint16_t notes[] = {523, 659, 784, 659, 880, 784};
    static const uint8_t len[] = {2, 2, 2, 1, 1, 4};  // in 1/12 of the clip
    size_t pos = 0;
    for (int n = 0; n < 6; ++n) {
        const size_t count = DUSHI_FRAMES * len[n] / 12;
        const uint32_t period = DUSHI_RATE / notes[n];
        for (size_t i = 0; i < count && pos < DUSHI_FRAMES; ++i, ++pos) {
            const int amp = int(9000 - (9000 * i) / (count + 1));
            const uint32_t ph = uint32_t(i % period);
            // Triangle wave for a softer, steel-pan-ish tone.
            const int tri = ph < period / 2 ? int(ph * 4 * 1000 / period) - 1000
                                            : 3000 - int(ph * 4 * 1000 / period);
            DUSHI_TUNE[pos] = int16_t(tri * amp / 1000);
        }
    }
    while (pos < DUSHI_FRAMES) DUSHI_TUNE[pos++] = 0;
    DUSHI_TUNE_READY = true;
}

static void dushi_init(PocketOSAppContext&) {
    DUSHI_PRESS = 0.0f;
    if (!DUSHI_TUNE_READY) dushi_make_tune();
}

static void dushi_star(PocketOSAppContext& c,int cx,int cy,int r,uint16_t col) {
    const int s = r / 4;
    c.fill_triangle(cx, cy - r, cx - s, cy, cx + s, cy, col);
    c.fill_triangle(cx, cy + r, cx - s, cy, cx + s, cy, col);
    c.fill_triangle(cx - r, cy, cx, cy - s, cx, cy + s, col);
    c.fill_triangle(cx + r, cy, cx, cy - s, cx, cy + s, col);
}

static void dushi_button(const PocketOSAppContext& c,int& x,int& y,int& w,int& h) {
    w = c.width() * 2 / 3; if (w > 520) w = 520;
    h = 72; x = (c.width() - w) / 2; y = c.height() - h - 40;
}

static void dushi_update(PocketOSAppContext& c) {
    const int W = c.width(), H = c.height();
    const uint16_t blue = c.rgb565(65, 140, 205), yellow = c.rgb565(250, 215, 30);
    const uint16_t red = c.rgb565(225, 35, 45), white = 0xFFFF;
    c.clear(blue);
    const int band = H / 28 > 6 ? H / 28 : 6;
    c.fill_rect(0, H * 2 / 3, W, band, 0, yellow);
    c.fill_rect(0, H * 2 / 3 + band * 2, W, band, 0, yellow);
    const int r = H / 9;
    dushi_star(c, r + 24, r + 56, r + 4, white);
    dushi_star(c, r + 24, r + 56, r, red);
    c.center_text("Bon Bini, Mikey!", H / 7, PocketOSTextSize::Big, white);
    c.center_text("Team Dushi in PocketOS", H / 7 + 56, PocketOSTextSize::Normal, yellow);
    const int pw = W * 3 / 4 > 640 ? 640 : W * 3 / 4, ph = 120;
    const int px = (W - pw) / 2, py = H / 3;
    c.gui_panel(px, py, pw, ph, 22, true);
    c.center_text(DUSHI_WORDS[DUSHI_WORD][0], py + 22, PocketOSTextSize::Big,
                  c.theme_color(PocketOSThemeColor::Text));
    c.center_text(DUSHI_WORDS[DUSHI_WORD][1], py + 76, PocketOSTextSize::Normal,
                  c.theme_color(PocketOSThemeColor::Text));
    int bx, by, bw, bh; dushi_button(c, bx, by, bw, bh);
    char label[40];
    int n = DUSHI_TAPS, i = 0; char digits[12];
    do { digits[i++] = char('0' + n % 10); n /= 10; } while (n && i < 11);
    const char* base = "Dushi! x"; int k = 0;
    while (base[k]) { label[k] = base[k]; ++k; }
    while (i) label[k++] = digits[--i];
    label[k] = 0;
    c.gui_button(bx, by, bw, bh, DUSHI_TAPS ? label : "Dushi!", DUSHI_PRESS > 0.2f, false);
}

static bool dushi_event(PocketOSAppContext& c, const PocketOSEvent& event) {
    if (event.type != PocketOSEventType::Tap) return false;
    int bx, by, bw, bh; dushi_button(c, bx, by, bw, bh);
    if (event.x >= bx && event.x < bx + bw && event.y >= by && event.y < by + bh) {
        ++DUSHI_TAPS;
        DUSHI_PRESS = 1.0f;
        c.animate(DUSHI_PRESS, 0.0f, 220);
        if (!DUSHI_TUNE_READY) dushi_make_tune();
        if (!c.play_pcm(DUSHI_TUNE, DUSHI_FRAMES, DUSHI_RATE, 1)) c.beep(880, 120);
        return true;
    }
    DUSHI_WORD = (DUSHI_WORD + 1) % DUSHI_WORD_COUNT;
    c.beep(520, 20);
    return true;
}
#endif
