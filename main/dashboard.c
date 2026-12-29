// SPDX-License-Identifier: MIT
#include "dashboard.h"
#include "home_service.h"
#include "home_gateway.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(home_cn);
enum { INK = 0x172f40, MUTED = 0x526e7b, BG = 0xeff4f5, WHITE = 0xffffff,
       TEAL = 0x006f65, ALERT = 0xb5432f, SOFT = 0xdfeceb, POINTS = 24 };
static const unsigned accents[] = {0xcf5536, 0x256cb9, 0x947010};
static const unsigned tints[] = {0xffece4, 0xe5f2ff, 0xfff4cf};
typedef struct {
    lv_obj_t *value, *status, *plot, *range;
    float history[POINTS];
} metric_t;

static metric_t metrics[3];
static lv_obj_t *source, *link_state, *age, *network, *message, *mode, *controls[4];
static lv_obj_t *panel, *editor, *fields[4], *save, *hint;
static home_snapshot_t view;
static home_config_t draft, original;
static uint64_t last_second, hold_until;
static const char *local_note;
static bool editing;
static lv_obj_t *details, *detail_text;
static home_network_state_t network_state;
static unsigned head;
static const home_action_t actions[] = {HOME_AUTO, HOME_MANUAL_MODE, HOME_LIGHT_SET, HOME_FAN_SET};

static void put(lv_obj_t *label, const char *text)
{
    if (strcmp(lv_label_get_text(label), text)) lv_label_set_text(label, text);
}

static void tint(lv_obj_t *obj, unsigned color)
{
    if (!lv_color_eq(lv_obj_get_style_text_color(obj, LV_PART_MAIN), lv_color_hex(color)))
        lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
}

static void place(lv_obj_t *obj, int x, int y, int w, int h, unsigned bg, int radius)
{
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_style_bg_color(obj, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
}

static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, unsigned bg, int radius)
{
    lv_obj_t *obj = lv_obj_create(parent);
    place(obj, x, y, w, h, bg, radius);
    return obj;
}

static lv_obj_t *label(lv_obj_t *p, int x, int y, const char *text, unsigned color)
{
    lv_obj_t *l = lv_label_create(p);
    lv_label_set_text(l, text);
    lv_obj_set_pos(l, x, y);
    tint(l, color);
    return l;
}

static lv_obj_t *button(lv_obj_t *p, int x, int y, int w, int h, const char *text,
                        lv_event_cb_t cb, unsigned id)
{
    lv_obj_t *b = lv_button_create(p);
    place(b, x, y, w, h, SOFT, 13);
    lv_obj_set_style_bg_color(b, lv_color_hex(0xa7d3cb), LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(b, lv_color_hex(0xe8eeef), LV_STATE_DISABLED);
    lv_obj_set_style_text_color(b, lv_color_hex(0x70858c), LV_STATE_DISABLED);
    lv_obj_set_style_text_color(b, lv_color_hex(INK), 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(uintptr_t)id);
    return b;
}

static void highlight(lv_obj_t *button, bool selected)
{
    lv_color_t bg = lv_color_hex(selected ? TEAL : SOFT);
    if (!lv_color_eq(lv_obj_get_style_bg_color(button, LV_PART_MAIN), bg))
        lv_obj_set_style_bg_color(button, bg, 0);
    tint(button, selected ? WHITE : INK);
}

static bool ready(void)
{
    return view.simulated || (view.online && view.synced && view.outputs_known &&
                              view.stage >= 2 && view.request_result != HOME_RESULT_PENDING);
}

static bool submit(home_request_t *request)
{
    bool ok = home_submit(request);
    local_note = ok ? "请求已提交" : "队列已满，请重试";
    hold_until = view.uptime_ms + (ok ? 350 : 1800);
    return ok;
}

static void operate(lv_event_t *event)
{
    unsigned i = (uintptr_t)lv_event_get_user_data(event);
    if (!ready() || view.uptime_ms < hold_until || (i == 3 && !view.simulated && view.stage < 4)) return;
    home_request_t r = {.action = actions[i]};
    if (i >= 2) r.on = !(i == 2 ? view.state.light_on : view.state.fan_on);
    submit(&r);
}

static bool same_config(const home_config_t *a, const home_config_t *b)
{
    return a->fan_on_c == b->fan_on_c && a->fan_off_c == b->fan_off_c &&
        a->light_on_lux == b->light_on_lux && a->light_off_lux == b->light_off_lux &&
        a->stale_ms == b->stale_ms;
}

static void update_editor(void)
{
    char buf[36];
    float values[] = {draft.fan_on_c, draft.fan_off_c, draft.light_on_lux, draft.light_off_lux};
    for (int i = 0; i < 4; ++i) {
        snprintf(buf, sizeof(buf), i < 2 ? "%.2f °C" : "%.1f lx", values[i]);
        put(fields[i], buf);
    }
    bool changed = !same_config(&draft, &original);
    bool conflict = !same_config(&original, &view.state.config);
    bool valid = home_config_valid(&draft);
    put(hint, conflict ? "配置已变化，请返回后重试" :
        !valid ? "风扇开启温度应更高，开灯照度应更低" :
        !ready() ? "等待连接和同步" : "温度每次 0.5 °C，照度每次 10 lx");
    lv_obj_set_state(save, LV_STATE_DISABLED, !ready() || !valid || conflict || !changed);
}

enum { OPEN = 8, CLOSE, SAVE };
static void edit(lv_event_t *e)
{
    unsigned id = (uintptr_t)lv_event_get_user_data(e);
    if (id < OPEN) {
        float *values[] = {&draft.fan_on_c, &draft.fan_off_c, &draft.light_on_lux, &draft.light_off_lux};
        float *v = values[id / 2];
        const float step = id < 4 ? 0.5f : 10.0f;
        float next = *v + (id % 2 ? step : -step);
        if (next >= (id < 4 ? -40 : 0) && next <= (id < 4 ? 125 : 100000)) *v = next;
        update_editor();
        return;
    }
    if (id == SAVE) {
        if (!ready() || !home_config_valid(&draft) || !same_config(&original, &view.state.config) ||
            same_config(&draft, &original)) return;
        home_request_t r = {.action = HOME_CONFIG, .config = draft, .persist = !view.simulated};
        if (!submit(&r)) { put(hint, local_note); return; }
    }
    editing = id == OPEN;
    if (editing) { original = draft = view.state.config; update_editor(); }
    lv_obj_set_hidden(editor, !editing);
    lv_obj_set_hidden(panel, editing);
}

static bool bounds(const metric_t *m, float *lo, float *hi)
{
    *lo = INFINITY; *hi = -INFINITY;
    for (int i = 0; i < POINTS; ++i) {
        float v = m->history[i];
        if (v < *lo) *lo = v;
        if (v > *hi) *hi = v;
    }
    return *lo <= *hi;
}

// Invalid seconds remain empty. Do not interpolate through a sensor fault.
static void plot(lv_event_t *e)
{
    unsigned i = (uintptr_t)lv_event_get_user_data(e);
    metric_t *m = &metrics[i];
    float lo, hi;
    if (!bounds(m, &lo, &hi)) return;
    lv_area_t area;
    lv_obj_get_coords(m->plot, &area);
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.width = 3;
    line.round_start = line.round_end = true;
    line.color = lv_color_hex(accents[i]);
    bool previous = false;
    for (unsigned j = 0; j < POINTS; ++j) {
        float v = m->history[(head + j) % POINTS];
        if (!isfinite(v)) { previous = false; continue; }
        line.p2.x = area.x1 + 3 + 9 * j;
        line.p2.y = area.y2 - 4 - (hi == lo ? 14 : (int)(28 * (v - lo) / (hi - lo)));
        if (!previous) { line.p1 = line.p2; line.p1.x--; }
        lv_draw_line(lv_event_get_layer(e), &line);
        line.p1 = line.p2;
        previous = true;
    }
}

static void history(const float values[3], uint64_t second, bool reset)
{
    // Reserve one slot per second. A conversion can finish after a second
    // boundary; update that same slot immediately when the reading changes.
    const bool advance = reset || second != last_second;
    uint64_t count = second - last_second;
    if (reset || count > POINTS) count = POINTS;
    last_second = second;
    while (count) {
        for (unsigned i = 0; i < 3; ++i) metrics[i].history[head] = count == 1 ? values[i] : NAN;
        head = (head + 1) % POINTS;
        --count;
    }
    for (unsigned i = 0; i < 3; ++i) {
        if (!advance) {
            float *current = &metrics[i].history[(head + POINTS - 1) % POINTS];
            if (*current == values[i] || (isnan(*current) && isnan(values[i]))) continue;
            *current = values[i];
        }
        float lo, hi;
        char text[48] = "等待有效数据";
        if (bounds(&metrics[i], &lo, &hi))
            snprintf(text, sizeof(text), i == 2 ? "24 s    %.0f  ~  %.0f" : "24 s    %.1f  ~  %.1f", lo, hi);
        put(metrics[i].range, text);
        lv_obj_invalidate(metrics[i].plot);
    }
}

static void build_editor(lv_obj_t *screen)
{
    editor = box(screen, 0, 0, 800, 480, BG, 0);
    lv_obj_set_hidden(editor, true);
    label(editor, 26, 24, "自动控制   /   阈值设置", INK);
    button(editor, 656, 12, 120, 47, "返回", edit, CLOSE);
    const char *names[] = {"风扇开启温度", "风扇关闭温度", "开灯照度", "关灯照度"};
    for (int i = 0; i < 4; ++i) {
        lv_obj_t *row = box(editor, 24, 73 + i * 80, 752, 70, WHITE, 14);
        label(row, 22, 21, names[i], INK);
        button(row, 400, 9, 72, 52, "-", edit, i * 2);
        fields[i] = label(row, 476, 21, "", INK);
        lv_obj_set_width(fields[i], 176);
        lv_obj_set_style_text_align(fields[i], LV_TEXT_ALIGN_CENTER, 0);
        button(row, 656, 9, 72, 52, "+", edit, i * 2 + 1);
    }
    hint = label(editor, 28, 421, "", MUTED);
    save = button(editor, 590, 405, 186, 56, "应用设置", edit, SAVE);
    highlight(save, true);
}

static void show_diagnostics(lv_event_t *event)
{
    bool show = lv_event_get_user_data(event) != NULL;
    lv_obj_set_hidden(panel, show);
    lv_obj_set_hidden(details, !show);
}

static void update_diagnostics(void)
{
    char text[560], link[40] = "--", age_text[40] = "--";
    if (view.online) snprintf(link, sizeof(link), "%lu ms", (unsigned long)view.link_age_ms);
    if ((view.online && view.source) || view.simulated)
        snprintf(age_text, sizeof(age_text), "%lu ms", (unsigned long)view.sample_age_ms);
    snprintf(text, sizeof(text),
             "STM32   /   S%d       USB  %s       状态更新  %s\n"
             "样本  %s       过期时间  %lu ms       %s\n"
             "温湿度  %s       光照  %s\n"
             "Wi-Fi   %s       IP   %s       MQTT   %s\n"
             "网络   %s\n"
             "指令   %s\n"
             "运行时间  %lu s       拒绝请求  %lu",
             view.stage, view.online ? "在线" : "离线", link, age_text,
             (unsigned long)view.state.config.stale_ms,
             view.simulated ? "模拟" : view.source == 1 ? "测试数据" :
             view.source == 2 ? "实时采集" : "等待",
             view.stale ? "--" : view.state.temperature_fault || view.state.humidity_fault ? "故障" : "正常",
             view.stale ? "--" : view.state.light_fault ? "故障" : "正常",
             network_state.wifi ? "在线" : "离线", network_state.wifi ? network_state.ip : "--",
             network_state.mqtt ? "在线" : "离线", home_network_hint(&network_state),
             view.request_status, (unsigned long)(view.uptime_ms / 1000), (unsigned long)view.rejected_requests);
    put(detail_text, text);
}

void dashboard_create(lv_obj_t *screen)
{
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_style_text_font(screen, &home_cn, 0);
    panel = box(screen, 0, 0, 800, 480, BG, 0);
    box(panel, 22, 22, 7, 25, TEAL, 3);
    label(panel, 40, 20, "居家环境", INK);
    source = label(panel, 156, 20, "", MUTED);
    link_state = label(panel, 376, 20, "", TEAL);
    button(panel, 528, 10, 110, 48, "诊断", show_diagnostics, 1);
    button(panel, 650, 10, 130, 48, "阈值设置", edit, OPEN);
    const char *names[] = {"室内温度", "相对湿度", "环境光照"};
    const char *units[] = {"°C", "%", "lx"};
    for (unsigned i = 0; i < 3; ++i) {
        metric_t *m = &metrics[i];
        lv_obj_t *card = box(panel, 20 + i * 258, 70, 244, 198, WHITE, 18);
        box(card, 17, 20, 10, 10, accents[i], 5);
        label(card, 36, 11, names[i], INK);
        m->status = label(card, 154, 11, "", MUTED);
        m->value = label(card, 16, 48, "--", INK);
        lv_obj_set_style_text_font(m->value, &lv_font_montserrat_36, 0);
        label(card, 194, 60, units[i], MUTED);
        m->plot = box(card, 15, 105, 214, 37, tints[i], 7);
        lv_obj_add_event_cb(m->plot, plot, LV_EVENT_DRAW_MAIN, (void *)(uintptr_t)i);
        m->range = label(card, 16, 155, "", MUTED);
        for (int j = 0; j < POINTS; ++j) m->history[j] = NAN;
    }
    last_second = UINT64_MAX;
    lv_obj_t *control = box(panel, 20, 282, 760, 132, WHITE, 18);
    mode = label(control, 18, 12, "", INK);
    message = label(control, 227, 12, "", MUTED);
    const char *captions[] = {"自动", "手动", "照明", "风扇"};
    for (unsigned i = 0; i < 4; ++i)
        controls[i] = button(control, 16 + i * 185, 54, 173, 60, captions[i], operate, i);
    network = label(panel, 22, 432, "", MUTED);
    age = label(panel, 602, 432, "", MUTED);
    build_editor(screen);
    details = box(screen, 0, 0, 800, 480, BG, 0);
    lv_obj_set_hidden(details, true);
    label(details, 26, 24, "连接诊断   /   STM32 + ESP32-S31", INK);
    button(details, 656, 12, 120, 47, "返回", show_diagnostics, 0);
    lv_obj_t *card = box(details, 20, 76, 760, 382, WHITE, 18);
    detail_text = label(card, 20, 22, "", INK);
    lv_obj_set_width(detail_text, 720);
    lv_obj_set_style_text_line_space(detail_text, 18, 0);
}

void dashboard_update(const home_snapshot_t *v, const home_network_state_t *net)
{
    char buf[128];
    bool reset = v->online != view.online || v->source != view.source || v->stage != view.stage || v->simulated != view.simulated;
    view = *v;
    network_state = *net;
    const home_state_t *s = &v->state;
    bool known = v->simulated || (v->online && v->outputs_known && v->stage >= 2);
    bool valid = (v->simulated || (v->online && v->source)) && !v->stale;
    if (v->simulated) put(source, "离线模拟  SIM");
    else if (!v->online) put(source, "STM32  离线");
    else {
        snprintf(buf, sizeof(buf), "S%d  /  %s", v->stage,
                 v->source == 2 ? "实时采集" : v->source == 1 ? "测试数据" : "等待采集");
        put(source, buf);
    }
    put(link_state, v->simulated ? "模拟模式" : !v->online ? "USB  等待连接" :
        !v->synced ? "USB  同步中" : "USB  已同步");
    tint(link_state, v->synced && !v->simulated ? TEAL : ALERT);
    float data[] = {s->sample.temperature_c, s->sample.humidity_pct, s->sample.illuminance_lux};
    bool fault[] = {s->temperature_fault, s->humidity_fault, s->light_fault};
    for (unsigned i = 0; i < 3; ++i) {
        bool ok = valid && !fault[i];
        if (ok) snprintf(buf, sizeof(buf), i == 2 ? "%.0f" : "%.1f", data[i]);
        else data[i] = NAN;
        put(metrics[i].value, ok ? buf : "--");
        put(metrics[i].status, ok ? "正常" : valid ? "故障" : v->online && v->source ? "已过期" : "等待");
        tint(metrics[i].status, ok ? TEAL : ALERT);
    }
    history(data, v->uptime_ms / 1000, reset);
    put(mode, !known ? "设备状态未知" : s->automatic ? "自动控制" : "手动控制");
    const char *notice = "点击设备切换至手动，状态以主控回报为准";
    if (!known) notice = v->online ? "当前阶段仅支持通信" : "等待双板连接，控制已暂停";
    else if (v->uptime_ms < hold_until) notice = local_note;
    else if (!v->synced) notice = "配置同步中";
    else switch (v->request_result) {
        case HOME_RESULT_ACK: notice = "主控已确认指令，不含负载反馈"; break;
        case HOME_RESULT_REJECTED: notice = "请求未执行，请稍后重试"; break;
        case HOME_RESULT_TIMEOUT: notice = "请求超时，请核对设备状态"; break;
        case HOME_RESULT_PENDING: notice = "等待主控确认"; break;
        case HOME_RESULT_SAVED: notice = "设置已保存"; break;
        case HOME_RESULT_SAVE_ERROR: notice = "设置保存失败"; break;
        case HOME_RESULT_SIMULATED: notice = "仅模拟操作"; break;
        default: break;
    }
    put(message, notice);
    bool fan = v->simulated || v->stage >= 4;
    bool led = !v->simulated && v->stage < 4;
    put(lv_obj_get_child(controls[2], 0), !known ? "照明  --" :
        led ? (s->light_on ? "板载灯  开" : "板载灯  关") : (s->light_on ? "照明  开" : "照明  关"));
    put(lv_obj_get_child(controls[3], 0), !known ? "风扇  --" : !fan ? "风扇  未启用" :
        s->fan_on ? "风扇  开" : "风扇  关");
    bool selected[] = {s->automatic, !s->automatic, s->light_on, s->fan_on};
    for (int i = 0; i < 4; ++i) {
        highlight(controls[i], known && selected[i]);
        lv_obj_set_state(controls[i], LV_STATE_DISABLED,
                         !ready() || (i == 3 && !fan));
    }
    snprintf(buf, sizeof(buf), "Wi-Fi  %s      MQTT  %s      SD  %s", net->wifi ? net->ip : "离线",
             net->mqtt ? "在线" : "离线", v->sd_ok ? "正常" : "未就绪");
    put(network, buf);
    if (valid) snprintf(buf, sizeof(buf), "样本  %lu ms", (unsigned long)v->sample_age_ms);
    put(age, valid ? buf : "样本  --");
    if (editing) update_editor();
    if (!lv_obj_is_hidden(details)) update_diagnostics();
}
