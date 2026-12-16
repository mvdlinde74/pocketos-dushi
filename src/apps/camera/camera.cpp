// CAMERA - simple photo PoC. The platform delivers a captured frame as a
// 160x120 RGB565 file (apps/cam_inbox.raw); the app moves it into one of six
// photo slots (apps/cam0.raw .. apps/cam5.raw) and shows it full size.
#if POCKET_OS_APP_CAMERA
#include "settings.h"

constexpr uint16_t CAMERA_ACCENT = 0x2D7F;
constexpr int CAM_W = 160, CAM_H = 120, CAM_SLOTS = 6, CAM_SCALE = 3;
constexpr size_t CAM_BYTES = CAM_W * CAM_H * 2;
// Layout in the 800x480 logical screen; the web host mirrors SHUTTER_*.
constexpr int CAM_PX = 16, CAM_PY = 52;
constexpr int CAM_RX = 512, CAM_RW = 272;
constexpr int CAM_SHUTTER_Y = 60, CAM_SHUTTER_H = 110;
constexpr int CAM_NAV_Y = 190, CAM_NAV_H = 70;
constexpr int CAM_DEL_Y = 280, CAM_DEL_H = 64;

static uint16_t CAM_PIXELS[CAM_W * CAM_H];
static uint16_t CAM_SCRATCH[CAM_W * CAM_H];
static bool CAM_USED[CAM_SLOTS];
static int CAM_CURRENT = -1;
static uint32_t CAM_LAST_POLL = 0;
static const char* CAM_MESSAGE = "";
static int CAM_SEL_WRITTEN = -2;
static const PocketOSSurface CAM_SURFACE = {PocketOSSurfaceFormat::RGB565, CAM_W, CAM_H,
                                            CAM_BYTES, CAM_PIXELS};
static const PocketOSImage CAM_IMAGE = {PocketOSImageType::RGB565, &CAM_SURFACE};

static void cam_slot_name(int slot, char* out) {
    const char* base = "apps/cam0.raw";
    int i = 0; while (base[i]) { out[i] = base[i]; ++i; } out[i] = 0;
    out[8] = char('0' + slot);
}

static bool cam_load(PocketOSAppContext& c, int slot) {
    char name[16]; cam_slot_name(slot, name);
    size_t size = 0;
    return c.read_file(name, CAM_PIXELS, CAM_BYTES, size) && size == CAM_BYTES;
}

static int cam_count() { int n = 0; for (bool u : CAM_USED) n += u; return n; }

static void cam_scan(PocketOSAppContext& c) {
    CAM_CURRENT = -1;
    for (int s = 0; s < CAM_SLOTS; ++s) {
        char name[16]; cam_slot_name(s, name);
        size_t size = 0;
        CAM_USED[s] = c.read_file(name, CAM_SCRATCH, CAM_BYTES, size) && size == CAM_BYTES;
        if (CAM_USED[s]) CAM_CURRENT = s;
    }
    if (CAM_CURRENT >= 0) cam_load(c, CAM_CURRENT);
}

static void camera_init(PocketOSAppContext& c) {
    CAM_MESSAGE = "";
    CAM_SEL_WRITTEN = -2;
    cam_scan(c);
}

static void cam_poll_inbox(PocketOSAppContext& c) {
    size_t size = 0;
    if (!c.read_file("apps/cam_inbox.raw", CAM_SCRATCH, CAM_BYTES, size) || size != CAM_BYTES)
        return;
    int slot = -1;
    for (int s = 0; s < CAM_SLOTS; ++s) if (!CAM_USED[s]) { slot = s; break; }
    if (slot < 0) {
        CAM_MESSAGE = "Geheugen vol: wis eerst een foto";
    } else {
        char name[16]; cam_slot_name(slot, name);
        if (c.write_file(name, CAM_SCRATCH, CAM_BYTES)) {
            CAM_USED[slot] = true; CAM_CURRENT = slot;
            for (size_t i = 0; i < CAM_W * CAM_H; ++i) CAM_PIXELS[i] = CAM_SCRATCH[i];
            CAM_MESSAGE = "Foto opgeslagen";
            c.beep(1200, 40);
        } else {
            CAM_MESSAGE = "Opslaan mislukt";
        }
    }
    c.write_file("apps/cam_inbox.raw", CAM_SCRATCH, 0);
    c.invalidate();
}

static void cam_step(PocketOSAppContext& c, int dir) {
    if (cam_count() == 0) return;
    int s = CAM_CURRENT;
    for (int k = 0; k < CAM_SLOTS; ++k) {
        s = (s + dir + CAM_SLOTS) % CAM_SLOTS;
        if (CAM_USED[s]) { CAM_CURRENT = s; cam_load(c, s); return; }
    }
}

static void camera_update(PocketOSAppContext& c) {
    if (c.millis() - CAM_LAST_POLL > 400) { CAM_LAST_POLL = c.millis(); cam_poll_inbox(c); }
    const uint16_t bg = c.rgb565(18, 22, 30), white = 0xFFFF;
    c.clear(bg);
    const int pw = CAM_W * CAM_SCALE, ph = CAM_H * CAM_SCALE;
    if (CAM_CURRENT >= 0) {
        c.draw_image(CAM_IMAGE, CAM_PX, CAM_PY, CAM_SCALE);
    } else {
        c.fill_rect(CAM_PX, CAM_PY, pw, ph, 18, c.rgb565(40, 46, 58));
        const char* t1 = "Nog geen foto's";
        const char* t2 = "Tik op FOTO MAKEN";
        c.text(CAM_PX + (pw - c.text_width(t1, PocketOSTextSize::Normal)) / 2, CAM_PY + ph / 2 - 30,
               PocketOSTextSize::Normal, white, t1);
        c.text(CAM_PX + (pw - c.text_width(t2, PocketOSTextSize::Small)) / 2, CAM_PY + ph / 2 + 10,
               PocketOSTextSize::Small, white, t2);
    }
    c.gui_button(CAM_RX, CAM_SHUTTER_Y, CAM_RW, CAM_SHUTTER_H, "FOTO MAKEN", false, true);
    const int half = (CAM_RW - 16) / 2;
    c.gui_button(CAM_RX, CAM_NAV_Y, half, CAM_NAV_H, "<", false, false);
    c.gui_button(CAM_RX + half + 16, CAM_NAV_Y, half, CAM_NAV_H, ">", false, false);
    c.gui_button(CAM_RX, CAM_DEL_Y, half, CAM_DEL_H, "WISSEN", false, false);
    c.gui_button(CAM_RX + half + 16, CAM_DEL_Y, half, CAM_DEL_H, "BEWAREN", false, false);
    if (CAM_SEL_WRITTEN != CAM_CURRENT) {   // tell the host which photo is shown
        const uint8_t sel = uint8_t(CAM_CURRENT < 0 ? 255 : CAM_CURRENT);
        if (c.write_file("apps/cam_sel.dat", &sel, 1)) CAM_SEL_WRITTEN = CAM_CURRENT;
    }
    char line[32] = "Foto 0 van 0 (max 6)";
    if (CAM_CURRENT >= 0) {
        int idx = 0; for (int s = 0; s <= CAM_CURRENT; ++s) idx += CAM_USED[s];
        line[5] = char('0' + idx);
    }
    line[11] = char('0' + cam_count());
    c.text(CAM_RX, 372, PocketOSTextSize::Normal, white, line);
    if (CAM_MESSAGE[0]) c.text(CAM_RX, 412, PocketOSTextSize::Small, c.rgb565(250, 215, 30), CAM_MESSAGE);
}

static bool cam_hit(const PocketOSEvent& e, int x, int y, int w, int h) {
    return e.x >= x && e.x < x + w && e.y >= y && e.y < y + h;
}

static bool camera_event(PocketOSAppContext& c, const PocketOSEvent& e) {
    if (e.type != PocketOSEventType::Tap) return false;
    const int half = (CAM_RW - 16) / 2;
    if (cam_hit(e, CAM_RX, CAM_SHUTTER_Y, CAM_RW, CAM_SHUTTER_H)) {
        CAM_MESSAGE = "Camera openen...";   // the host opens the picker
        return true;
    }
    if (cam_hit(e, CAM_RX, CAM_NAV_Y, half, CAM_NAV_H)) { cam_step(c, -1); CAM_MESSAGE = ""; return true; }
    if (cam_hit(e, CAM_RX + half + 16, CAM_NAV_Y, half, CAM_NAV_H)) { cam_step(c, 1); CAM_MESSAGE = ""; return true; }
    if (cam_hit(e, CAM_RX + half + 16, CAM_DEL_Y, half, CAM_DEL_H)) {
        CAM_MESSAGE = CAM_CURRENT >= 0 ? "Bewaard in Downloads" : "Nog geen foto";  // host saves
        return true;
    }
    if (cam_hit(e, CAM_RX, CAM_DEL_Y, half, CAM_DEL_H) && CAM_CURRENT >= 0) {
        char name[16]; cam_slot_name(CAM_CURRENT, name);
        c.write_file(name, CAM_SCRATCH, 0);
        CAM_USED[CAM_CURRENT] = false;
        CAM_MESSAGE = "Foto gewist";
        const int was = CAM_CURRENT; CAM_CURRENT = -1;
        for (int k = 1; k <= CAM_SLOTS; ++k) {
            const int s = (was - k + CAM_SLOTS) % CAM_SLOTS;
            if (CAM_USED[s]) { CAM_CURRENT = s; cam_load(c, s); break; }
        }
        return true;
    }
    return false;
}
#endif
