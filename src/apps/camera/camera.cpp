// CAMERA - Team Dushi photo app (proof of concept).
// The platform delivers a captured frame as a 160x120 RGB565 file
// (apps/cam_inbox.raw); the app files it into one of six slots
// (apps/cam0.raw .. apps/cam5.raw). apps/cam_sel.dat tells the host which
// photo is on screen (for BEWAREN). Layout constants are mirrored by the
// web host, which lays its live <video> over the viewfinder.
#if POCKET_OS_APP_CAMERA
#include "settings.h"

constexpr uint16_t CAMERA_ACCENT = 0xFEA0;
constexpr int CAM_W = 160, CAM_H = 120, CAM_SLOTS = 6, CAM_SCALE = 3;
constexpr size_t CAM_BYTES = CAM_W * CAM_H * 2;
// Viewfinder
constexpr int CAM_PX = 16, CAM_PY = 52, CAM_PW = CAM_W * CAM_SCALE, CAM_PH = CAM_H * CAM_SCALE;
// Right panel
constexpr int CAM_SHUT_X = 648, CAM_SHUT_Y = 110, CAM_SHUT_R = 48;
constexpr int CAM_TH_X = 520, CAM_TH_Y = 196, CAM_TH_W = 80, CAM_TH_H = 60, CAM_TH_GAP = 8;
constexpr int CAM_BTN_Y = 342, CAM_BTN_H = 50, CAM_BTN_W = 124;
constexpr int CAM_DEL_X = 520, CAM_SAVE_X = 652;

static uint16_t CAM_PHOTOS[CAM_SLOTS][CAM_W * CAM_H];
static uint16_t CAM_SCRATCH[CAM_W * CAM_H];
static PocketOSSurface CAM_SURF[CAM_SLOTS];
static PocketOSImage CAM_IMG[CAM_SLOTS];
static bool CAM_USED[CAM_SLOTS];
static int CAM_CURRENT = -1;
static uint32_t CAM_LAST_POLL = 0, CAM_FLASH_AT = 0, CAM_MSG_AT = 0;
static const char* CAM_MESSAGE = "";
static int CAM_SEL_WRITTEN = -2;
static float CAM_SHUT_PRESS = 0.0f;

constexpr uint32_t CAM_CLICK_RATE = 16000;
constexpr size_t CAM_CLICK_FRAMES = CAM_CLICK_RATE / 6;
static int16_t CAM_CLICK[CAM_CLICK_FRAMES];
static bool CAM_CLICK_READY = false;

// Two short filtered noise bursts: a mechanical "ka-chik" shutter.
static void cam_make_click() {
    uint32_t seed = 0x1234567u; int prev = 0;
    for (size_t i = 0; i < CAM_CLICK_FRAMES; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const int noise = int((seed >> 16) & 0xFFFF) - 32768;
        const size_t second = CAM_CLICK_FRAMES * 55 / 100;
        int env = 0;
        if (i < 700) env = 20000 - int(i) * 28;
        else if (i >= second && i < second + 900) env = 26000 - int(i - second) * 28;
        prev = (prev * 3 + noise) / 4;
        CAM_CLICK[i] = int16_t(env > 0 ? (prev / 2) * env / 32768 : 0);
    }
    CAM_CLICK_READY = true;
}

static void cam_slot_name(int slot, char* out) {
    const char* base = "apps/cam0.raw";
    int i = 0; while (base[i]) { out[i] = base[i]; ++i; } out[i] = 0;
    out[8] = char('0' + slot);
}

static int cam_count() { int n = 0; for (bool u : CAM_USED) n += u; return n; }

static void camera_init(PocketOSAppContext& c) {
    CAM_MESSAGE = ""; CAM_SEL_WRITTEN = -2; CAM_CURRENT = -1; CAM_SHUT_PRESS = 0.0f;
    if (!CAM_CLICK_READY) cam_make_click();
    for (int s = 0; s < CAM_SLOTS; ++s) {
        CAM_SURF[s] = {PocketOSSurfaceFormat::RGB565, CAM_W, CAM_H, CAM_BYTES, CAM_PHOTOS[s]};
        CAM_IMG[s] = {PocketOSImageType::RGB565, &CAM_SURF[s]};
        char name[16]; cam_slot_name(s, name);
        size_t size = 0;
        CAM_USED[s] = c.read_file(name, CAM_PHOTOS[s], CAM_BYTES, size) && size == CAM_BYTES;
        if (CAM_USED[s]) CAM_CURRENT = s;
    }
}

static void cam_say(PocketOSAppContext& c, const char* text) { CAM_MESSAGE = text; CAM_MSG_AT = c.millis(); }

static void cam_poll_inbox(PocketOSAppContext& c) {
    size_t size = 0;
    if (!c.read_file("apps/cam_inbox.raw", CAM_SCRATCH, CAM_BYTES, size) || size != CAM_BYTES)
        return;
    int slot = -1;
    for (int s = 0; s < CAM_SLOTS; ++s) if (!CAM_USED[s]) { slot = s; break; }
    if (slot < 0) {
        cam_say(c, "Vol: wis eerst een foto");
    } else {
        char name[16]; cam_slot_name(slot, name);
        if (c.write_file(name, CAM_SCRATCH, CAM_BYTES)) {
            for (size_t i = 0; i < CAM_W * CAM_H; ++i) CAM_PHOTOS[slot][i] = CAM_SCRATCH[i];
            CAM_USED[slot] = true; CAM_CURRENT = slot;
            CAM_FLASH_AT = c.millis();
            if (!c.play_pcm(CAM_CLICK, CAM_CLICK_FRAMES, CAM_CLICK_RATE, 1)) c.beep(1400, 30);
            cam_say(c, "Foto opgeslagen");
        } else {
            cam_say(c, "Opslaan mislukt");
        }
    }
    c.write_file("apps/cam_inbox.raw", CAM_SCRATCH, 0);
}

static void cam_brackets(PocketOSAppContext& c, int x, int y, int w, int h, uint16_t col) {
    const int L = 34, T = 4, o = 6;
    const int x0 = x - o, y0 = y - o, x1 = x + w + o, y1 = y + h + o;
    c.fill_rect(x0, y0, L, T, 0, col); c.fill_rect(x0, y0, T, L, 0, col);
    c.fill_rect(x1 - L, y0, L, T, 0, col); c.fill_rect(x1 - T, y0, T, L, 0, col);
    c.fill_rect(x0, y1 - T, L, T, 0, col); c.fill_rect(x0, y1 - L, T, L, 0, col);
    c.fill_rect(x1 - L, y1 - T, L, T, 0, col); c.fill_rect(x1 - T, y1 - L, T, L, 0, col);
}

static void cam_pill(PocketOSAppContext& c, int x, int y, int w, int h, const char* label,
                     uint16_t fill, uint16_t ink) {
    c.fill_rect(x, y, w, h, h / 2, fill);
    c.text(x + (w - c.text_width(label, PocketOSTextSize::Small)) / 2,
           y + (h - c.text_height(PocketOSTextSize::Small)) / 2, PocketOSTextSize::Small, ink, label);
}

static void camera_update(PocketOSAppContext& c) {
    const uint32_t now = c.millis();
    if (now - CAM_LAST_POLL > 250) { CAM_LAST_POLL = now; cam_poll_inbox(c); }
    if (CAM_SEL_WRITTEN != CAM_CURRENT) {
        const uint8_t sel = uint8_t(CAM_CURRENT < 0 ? 255 : CAM_CURRENT);
        if (c.write_file("apps/cam_sel.dat", &sel, 1)) CAM_SEL_WRITTEN = CAM_CURRENT;
    }
    const uint16_t bg = c.rgb565(10, 12, 16), panel = c.rgb565(24, 28, 36);
    const uint16_t white = 0xFFFF, grey = c.rgb565(140, 148, 160), gold = c.rgb565(255, 208, 0);
    const uint16_t red = c.rgb565(235, 60, 60);
    c.clear(bg);

    // Viewfinder: photo or empty state, framed by gold corner brackets.
    if (CAM_CURRENT >= 0) {
        c.draw_image(CAM_IMG[CAM_CURRENT], CAM_PX, CAM_PY, CAM_SCALE);
    } else {
        c.fill_rect(CAM_PX, CAM_PY, CAM_PW, CAM_PH, 10, panel);
        const char* t1 = "Klaar voor je eerste foto";
        const char* t2 = "Tik op de ronde knop";
        c.text(CAM_PX + (CAM_PW - c.text_width(t1, PocketOSTextSize::Normal)) / 2,
               CAM_PY + CAM_PH / 2 - 26, PocketOSTextSize::Normal, white, t1);
        c.text(CAM_PX + (CAM_PW - c.text_width(t2, PocketOSTextSize::Small)) / 2,
               CAM_PY + CAM_PH / 2 + 14, PocketOSTextSize::Small, grey, t2);
    }
    cam_brackets(c, CAM_PX, CAM_PY, CAM_PW, CAM_PH, gold);
    const uint32_t flash = now - CAM_FLASH_AT;
    if (CAM_FLASH_AT && flash < 160) c.fill_rect(CAM_PX, CAM_PY, CAM_PW, CAM_PH, 0, white);

    // Shutter: white ring, gold core that flushes red while pressed.
    const int R = CAM_SHUT_R;
    c.fill_circle(CAM_SHUT_X, CAM_SHUT_Y, R, white);
    c.fill_circle(CAM_SHUT_X, CAM_SHUT_Y, R - 6, bg);
    const int core = R - 12 - int(CAM_SHUT_PRESS * 6.0f);
    c.fill_circle(CAM_SHUT_X, CAM_SHUT_Y, core, CAM_SHUT_PRESS > 0.1f ? red : gold);
    char count[16] = "FOTO'S 0/6";
    count[7] = char('0' + cam_count());
    c.text(CAM_TH_X, CAM_TH_Y - 24, PocketOSTextSize::Small, grey, count);

    // Film strip: six thumbnails, the selected one outlined in gold.
    for (int s = 0; s < CAM_SLOTS; ++s) {
        const int tx = CAM_TH_X + (s % 3) * (CAM_TH_W + CAM_TH_GAP);
        const int ty = CAM_TH_Y + (s / 3) * (CAM_TH_H + CAM_TH_GAP);
        if (s == CAM_CURRENT) c.fill_rect(tx - 3, ty - 3, CAM_TH_W + 6, CAM_TH_H + 6, 8, gold);
        if (CAM_USED[s]) c.draw_image_scaled(CAM_IMG[s], tx, ty, CAM_TH_W, CAM_TH_H);
        else c.fill_rect(tx, ty, CAM_TH_W, CAM_TH_H, 6, panel);
    }

    const bool has = CAM_CURRENT >= 0;
    cam_pill(c, CAM_DEL_X, CAM_BTN_Y, CAM_BTN_W, CAM_BTN_H, "WISSEN", panel, has ? red : grey);
    cam_pill(c, CAM_SAVE_X, CAM_BTN_Y, CAM_BTN_W, CAM_BTN_H, "BEWAREN", has ? gold : panel, has ? bg : grey);

    if (CAM_MESSAGE[0] && now - CAM_MSG_AT < 2600)
        c.text(CAM_TH_X, 410, PocketOSTextSize::Small, gold, CAM_MESSAGE);
    else
        c.text(CAM_TH_X, 410, PocketOSTextSize::Small, grey, "Team Dushi Camera");
}

static bool cam_hit(const PocketOSEvent& e, int x, int y, int w, int h) {
    return e.x >= x && e.x < x + w && e.y >= y && e.y < y + h;
}

static bool camera_event(PocketOSAppContext& c, const PocketOSEvent& e) {
    if (e.type != PocketOSEventType::Tap) return false;
    const int R = CAM_SHUT_R + 10;
    if (cam_hit(e, CAM_SHUT_X - R, CAM_SHUT_Y - R, 2 * R, 2 * R)) {
        CAM_SHUT_PRESS = 1.0f; c.animate(CAM_SHUT_PRESS, 0.0f, 260);
        return true;   // the host captures the frame
    }
    for (int s = 0; s < CAM_SLOTS; ++s) {
        const int tx = CAM_TH_X + (s % 3) * (CAM_TH_W + CAM_TH_GAP);
        const int ty = CAM_TH_Y + (s / 3) * (CAM_TH_H + CAM_TH_GAP);
        if (cam_hit(e, tx, ty, CAM_TH_W, CAM_TH_H)) {
            if (CAM_USED[s]) { CAM_CURRENT = s; c.beep(900, 12); }
            return true;
        }
    }
    if (cam_hit(e, CAM_SAVE_X, CAM_BTN_Y, CAM_BTN_W, CAM_BTN_H)) {
        cam_say(c, CAM_CURRENT >= 0 ? "Bewaard in Downloads" : "Nog geen foto");
        return true;
    }
    if (cam_hit(e, CAM_DEL_X, CAM_BTN_Y, CAM_BTN_W, CAM_BTN_H) && CAM_CURRENT >= 0) {
        char name[16]; cam_slot_name(CAM_CURRENT, name);
        c.write_file(name, CAM_SCRATCH, 0);
        CAM_USED[CAM_CURRENT] = false;
        cam_say(c, "Foto gewist");
        const int was = CAM_CURRENT; CAM_CURRENT = -1;
        for (int k = 1; k <= CAM_SLOTS; ++k) {
            const int s = (was - k + CAM_SLOTS) % CAM_SLOTS;
            if (CAM_USED[s]) { CAM_CURRENT = s; break; }
        }
        return true;
    }
    return false;
}
#endif
