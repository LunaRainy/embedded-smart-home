// SPDX-License-Identifier: MIT
// Windows-only, offline bench. Real LVGL, sensor scheduler, H1 codec and both
// endpoints. I2C devices, GPIO, UART and the ESP task queue are emulated here.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "board.h"
#include "dashboard.h"
#include "home_service.h"
#include "home_remote.h"
#include "stm32_controller.h"

static uint16_t display_pixels[480][800], draw_buffer[40][800];
static uint32_t now, last_refresh;
static home_remote_t esp;
static stm32_controller_t stm;
static board_sensors_t sensors;
static home_snapshot_t snapshot;
static home_request_t pending;
static bool queued, dark, hot, sht_missing, bh_missing, disconnected;
static unsigned session = 10;
static lv_point_t pointer;
static lv_indev_t *mouse;
static bool down;
static HWND window;
static HFONT font;
static const wchar_t *const captions[][2] = {
    {L"1   遮光", L"1   恢复照明"}, {L"2   升温", L"2   恢复室温"},
    {L"3   断开温湿度", L"3   接回温湿度"}, {L"4   断开光照", L"4   接回光照"},
    {L"5   断开双板", L"5   重新连接"}
};

uint32_t board_millis(void) { return now; }

bool board_i2c_write(uint8_t addr, const uint8_t *data, size_t len)
{
    (void)data; (void)len;
    return (addr == 0x44 && !sht_missing) || (addr == 0x23 && !bh_missing);
}

bool board_i2c_read(uint8_t addr, uint8_t *data, size_t len)
{
    double seconds = now / 1000.0;
    if (addr == 0x44 && len == 6 && !sht_missing) {
        double t = (hot ? 31 : 24) + 0.95 * sin(seconds * .38);
        double h = 52 + 3 * sin(seconds * .32 + 1);
        unsigned raw[] = {(unsigned)lround((t + 45) * 65535 / 175), (unsigned)lround(h * 65535 / 100)};
        for (int i = 0; i < 2; ++i) {
            data[3*i] = raw[i] >> 8;
            data[3*i+1] = raw[i] & 255;
            data[3*i+2] = home_sht_crc(data + 3*i, 2);
        }
        return true;
    }
    if (addr == 0x23 && len == 2 && !bh_missing) {
        unsigned lux = (unsigned)lround(1.2 * (dark ? 42 + 8 * sin(seconds) : 330 + 46 * sin(seconds * .49)));
        data[0] = lux >> 8; data[1] = lux & 255;
        return true;
    }
    return false;
}

bool home_submit(const home_request_t *req)
{
    if (queued || disconnected) return false;
    pending = *req;
    queued = true;
    return true;
}

static bool wire(hl_message_t *m)
{
    char bytes[HL_FRAME_MAX + 1];
    size_t n = hl_encode(m, bytes, sizeof(bytes));
    hl_parser_t parser;
    hl_parser_init(&parser);
    for (size_t i = 0; i < n; ++i)
        if (hl_parser_feed(&parser, bytes[i], now, m)) return true;
    return false;
}

static bool exchange(hl_message_t tx)
{
    hl_message_t rx;
    if (!wire(&tx) || !sc_receive(&stm, &tx, now, &rx) || !wire(&rx)) return false;
    home_remote_receive(&esp, &rx, now);
    return true;
}

static void step(uint32_t elapsed)
{
    now += elapsed;
    lv_tick_inc(elapsed);
    home_sample_t sample;
    bool fresh = board_sensors_poll(&sensors, now, &sample);
    if (fresh) sc_sample(&stm, &sample, 2);
    sc_tick(&stm, now);
    if (!disconnected) {
        hl_message_t packet;
        if (queued) {
            queued = false;
            if (pending.action == HOME_CONFIG) {
                home_remote_config(&esp, &pending.config);
                snapshot.request_result = HOME_RESULT_PENDING;
                strcpy(snapshot.request_status, "PC SIM / RAM config, no flash write");
            } else {
                bool mode = pending.action == HOME_AUTO || pending.action == HOME_MANUAL_MODE;
                int target = mode ? pending.action == HOME_AUTO : pending.action == HOME_FAN_SET;
                bool ok = home_remote_request(&esp, mode ? HL_MODE : HL_SET, target, pending.on, now, &packet)
                          && exchange(packet) && !esp.pending && esp.last_result == 0;
                snapshot.request_result = ok ? HOME_RESULT_ACK : HOME_RESULT_REJECTED;
                strcpy(snapshot.request_status, ok ? "PC SIM / STM32 ACK" : "PC SIM / rejected");
            }
        }
        for (int i = 0; i < 3 && home_remote_poll(&esp, now, &packet); ++i)
            if (!exchange(packet)) break;
        if (esp.synced && snapshot.request_result == HOME_RESULT_PENDING)
            snapshot.request_result = HOME_RESULT_ACK;
        if (fresh) {
            sc_status(&stm, now, 0, 0, &packet);
            if (wire(&packet)) home_remote_receive(&esp, &packet, now);
        }
    }
    if (now - last_refresh >= 100) {
        last_refresh = now;
        home_remote_view(&esp, now, &snapshot.state, &snapshot.online, &snapshot.stale);
        snapshot.uptime_ms = now;
        snapshot.synced = esp.synced;
        snapshot.outputs_known = snapshot.online;
        snapshot.source = esp.source; snapshot.stage = esp.stage;
        snapshot.link_age_ms = now - esp.last_rx;
        snapshot.sample_age_ms = esp.sample_age + (now - esp.sample_received);
        home_network_state_t net = {0};
        dashboard_update(&snapshot, &net);
    }
    lv_timer_handler();
}

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *ptr)
{
    size_t n = (size_t)lv_area_get_width(a) * 2;
    for (int y = a->y1; y <= a->y2; ++y) {
        memcpy(&display_pixels[y][a->x1], ptr, n);
        ptr += n;
    }
    if (window && lv_display_flush_is_last(d)) {
        RECT lcd = {0,0,800,480};
        InvalidateRect(window, &lcd, FALSE);
    }
    lv_display_flush_ready(d);
}

static void read_pointer(lv_indev_t *dev, lv_indev_data_t *data)
{
    (void)dev;
    data->point = pointer;
    data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void touch(int x, int y, bool press)
{
    down = press;
    pointer = (lv_point_t){x,y};
    lv_indev_read(mouse);
}

static void toggle(unsigned index)
{
    switch (index) {
    case 0: dark = !dark; break;
    case 1: hot = !hot; break;
    case 2: sht_missing = !sht_missing; break;
    case 3: bh_missing = !bh_missing; break;
    case 4:
        disconnected = !disconnected;
        queued = false;
        if (disconnected) home_remote_detach(&esp);
        else home_remote_attach(&esp, ++session, now);
        snapshot.request_result = HOME_RESULT_NONE;
        strcpy(snapshot.request_status, "PC SIM / USB state changed");
        break;
    }
    if (window) InvalidateRect(window, NULL, FALSE);
}

static void paint(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    struct { BITMAPINFOHEADER header; DWORD masks[3]; } bi = {
        .header = {.biSize=sizeof(BITMAPINFOHEADER),.biWidth=800,.biHeight=-480,
                   .biPlanes=1,.biBitCount=16,.biCompression=BI_BITFIELDS},
        .masks = {0xf800,0x07e0,0x001f}
    };
    SetDIBitsToDevice(dc, 0, 0, 800, 480, 0, 0, 0, 480, display_pixels, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
    if (ps.rcPaint.bottom > 480) {
        RECT r = {0,480,800,576};
        HBRUSH bg = CreateSolidBrush(RGB(23,47,64));
        FillRect(dc, &r, bg);
        DeleteObject(bg);
        SetBkMode(dc, TRANSPARENT);
        HFONT old = SelectObject(dc, font);
        SetTextColor(dc, RGB(222,241,241));
        r = (RECT){18,480,780,520};
        DrawTextW(dc, L"电脑离线演示    /    双板与传感器均为模拟，阈值仅在本次运行有效    /    点击下方按钮或按数字键", -1, &r,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        bool active[] = {dark,hot,sht_missing,bh_missing,disconnected};
        for (unsigned i = 0; i < 5; ++i) {
            int x = 18 + i * 154;
            r = (RECT){x,520,x+146,562};
            HBRUSH b = CreateSolidBrush(active[i] ? RGB(255,215,155) : RGB(215,237,234));
            HGDIOBJ before = SelectObject(dc, b);
            HGDIOBJ pen = SelectObject(dc, GetStockObject(NULL_PEN));
            RoundRect(dc, r.left, r.top, r.right, r.bottom, 14, 14);
            SelectObject(dc, pen); SelectObject(dc, before); DeleteObject(b);
            SetTextColor(dc, RGB(23,47,64));
            DrawTextW(dc, captions[i][active[i]], -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        SelectObject(dc, old);
    }
    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK messages(HWND hwnd, UINT type, WPARAM key, LPARAM point)
{
    static DWORD last;
    int x = GET_X_LPARAM(point), y = GET_Y_LPARAM(point);
    switch (type) {
    case WM_CREATE: last = GetTickCount(); SetTimer(hwnd, 1, 16, NULL); return 0;
    case WM_TIMER: {
        DWORD current = GetTickCount();
        step(current - last); last = current;
        return 0;
    }
    case WM_PAINT: paint(hwnd); return 0;
    case WM_KEYDOWN:
        if (key >= '1' && key <= '5' && !(point & (1L << 30))) toggle((unsigned)key - '1');
        return 0;
    case WM_LBUTTONDOWN:
        if (y < 480) { SetCapture(hwnd); touch(x, y, true); }
        else if (y >= 520 && y < 562 && x >= 18 && x < 782 && (x - 18) % 154 < 146)
            toggle((x - 18) / 154);
        return 0;
    case WM_MOUSEMOVE:
        if (down) touch(x, y, true);
        return 0;
    case WM_LBUTTONUP:
        if (down) { touch(x, y, false); ReleaseCapture(); }
        return 0;
    case WM_CAPTURECHANGED:
        if (down) touch(-1, -1, false);
        return 0;
    case WM_DESTROY: KillTimer(hwnd, 1); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, type, key, point);
}

static void run_for(int ms)
{
    for (int i = 0; i < ms; i += 10) step(10);
}

static int self_test(void)
{
    run_for(1500);
    if (!snapshot.synced || snapshot.stale || snapshot.state.light_on || snapshot.source != 2) return 11;
    toggle(0); run_for(1200);
    if (!snapshot.state.light_on || snapshot.state.light_fault) return 12;
    toggle(1); toggle(2); run_for(1200);
    if (!snapshot.state.temperature_fault || snapshot.state.light_fault) return 13;
    toggle(2); toggle(3); run_for(1200);
    if (snapshot.state.temperature_fault || !snapshot.state.light_fault || snapshot.state.light_on) return 14;
    toggle(3); toggle(0); run_for(1200);
    if (snapshot.state.sample.temperature_c < 29 || snapshot.state.light_on) return 15;
    touch(490,365,true); run_for(70); touch(490,365,false); run_for(500);
    if (!stm.state.light_on || snapshot.state.automatic || snapshot.request_result != HOME_RESULT_ACK) return 16;
    toggle(4); run_for(5200);
    if (snapshot.online || !snapshot.stale || stm.state.light_on) return 17;
    toggle(4); run_for(500);
    if (!snapshot.synced || !snapshot.online || snapshot.stale || snapshot.state.light_on) return 18;
    return 0;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE prev, LPSTR cmd, int show)
{
    (void)prev;
    lv_init();
    lv_display_t *d = lv_display_create(800, 480);
    lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(d, draw_buffer, NULL, sizeof(draw_buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(d, flush);
    mouse = lv_indev_create();
    lv_indev_set_type(mouse, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(mouse, read_pointer);
    dashboard_create(lv_screen_active());
    sc_init(&stm, 3); home_remote_init(&esp, NULL);
    home_remote_attach(&esp, session, now);
    strcpy(snapshot.request_status, "PC SIM / No physical device");
    if (strstr(cmd, "--self-test")) return self_test();
    run_for(450);
    font = CreateFontW(-15,0,0,0,FW_MEDIUM,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,0,0,L"Microsoft YaHei UI");
    WNDCLASSW wc = {.lpfnWndProc=messages, .hInstance=instance, .lpszClassName=L"HomeScreenPreview",
                    .hCursor=LoadCursorW(NULL, MAKEINTRESOURCEW(32512))};
    if (!RegisterClassW(&wc)) return 2;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT outer = {0,0,800,576};
    AdjustWindowRect(&outer, style, FALSE);
    window = CreateWindowW(wc.lpszClassName, L"智能家居  v0.4.0    |    LVGL 离线预览    |    模拟数据",
                           style, CW_USEDEFAULT, CW_USEDEFAULT, outer.right - outer.left, outer.bottom - outer.top,
                           NULL, NULL, instance, NULL);
    if (!window) return 3;
    ShowWindow(window, show);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    DeleteObject(font);
    return 0;
}
