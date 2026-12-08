#include "frame.h"

#include <commdlg.h>
#include <errno.h>
#include <math.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <wctype.h>
#include <windowsx.h>

enum ControlId {
    ID_OBJECTS = 100, ID_LIGHTS, ID_CAMERA, ID_PRESET, ID_SAVE, ID_QUALITY,
    ID_LIST, ID_ADD, ID_DELETE, ID_FINISH, ID_COLOR, ID_APPLY, ID_CAMERA_HOME,
    ID_FIELD = 150, ID_MODEL = 200
};
enum Tab { TAB_OBJECTS, TAB_LIGHTS, TAB_CAMERA };

typedef struct {
    HWND window, tabs[3], preset, save, quality, list, add, remove, finish, color, apply, home;
    HWND fields[9], labels[5];
    HBRUSH panel_brush, input_brush;
    HFONT font, medium, title, caption;
    int dpi, logical_width, logical_height, side_x;
    RECT picture, viewport;
    Scene scene;
    ModelLibrary library;
    RenderQueue queue;
    Frame *frame;
    LONG serial;
    enum Tab tab;
    int object, light;
    uint32_t draft_color;
    COLORREF custom_colors[16];
    wchar_t status[240];
    bool queue_ready, edited, status_error;
    bool orbiting, dragged;
    POINT orbit_start;
    Camera orbit_camera;
} App;

static const COLORREF background_color = RGB(19, 23, 31);
static const COLORREF panel_color = RGB(27, 33, 44);
static const COLORREF input_color = RGB(35, 44, 58);
static const COLORREF text_color = RGB(237, 241, 247);
static const COLORREF subtle_color = RGB(163, 177, 196);
static const COLORREF border_color = RGB(53, 65, 81);
static const COLORREF accent_color = RGB(242, 188, 120);
static const int frame_widths[] = {640, 960, 1600};
static const int frame_heights[] = {360, 540, 900};
static const wchar_t app_class[] = L"Scenograph.Main";

static int px(const App *app, int value) { return MulDiv(value, app->dpi, 96); }

static RECT rect_at(const App *app, int x, int y, int width, int height)
{
    return (RECT){px(app, x), px(app, y), px(app, x + width), px(app, y + height)};
}

static HWND control(App *app, const wchar_t *class_name, const wchar_t *text,
                    DWORD styles, int id)
{
    HWND child = CreateWindowExW(0, class_name, text, WS_CHILD | styles, 0, 0, 0, 0,
                                 app->window, (HMENU)(INT_PTR)id,
                                 GetModuleHandleW(NULL), NULL);
    SendMessageW(child, WM_SETFONT, (WPARAM)app->font, FALSE);
    return child;
}

static HWND button(App *app, const wchar_t *text, int id)
{
    return control(app, L"BUTTON", text, WS_TABSTOP | BS_OWNERDRAW, id);
}

static void place_control(App *app, HWND child, int x, int y, int w, int h, bool visible)
{
    if (visible) MoveWindow(child, px(app, x), px(app, y), px(app, w), px(app, h), TRUE);
    ShowWindow(child, visible ? SW_SHOWNA : SW_HIDE);
}

static void update_layout(App *app)
{
    RECT client;
    GetClientRect(app->window, &client);
    int w = app->logical_width = MulDiv(client.right, 96, app->dpi);
    int h = app->logical_height = MulDiv(client.bottom, 96, app->dpi);
    if (w < 700 || h < 450) return;
    int x = app->side_x = w - 24 - 342;
    int qx = w - 24 - 139 - 12 - 124;
    place_control(app, app->preset, qx - 128, 24, 116, 34, true);
    place_control(app, app->quality, qx, 26, 124, 160, true);
    place_control(app, app->save, qx + 136, 24, 139, 34, true);
    app->viewport = rect_at(app, 24, 85, x - 40, h - 132);
    RECT view = rect_at(app, 36, 132, x - 64, h - 220);
    int view_w = view.right - view.left, view_h = view.bottom - view.top;
    int image_w = view_w, image_h = MulDiv(view_w, 9, 16);
    if (image_h > view_h) {
        image_h = view_h;
        image_w = MulDiv(view_h, 16, 9);
    }
    int left = view.left + (view_w - image_w) / 2;
    int top = view.top + (view_h - image_h) / 2;
    app->picture = (RECT){left, top, left + image_w, top + image_h};

    for (int i = 0; i < 3; ++i)
        place_control(app, app->tabs[i], x + 12 + i * 108, 98, 102, 32, true);
    x += 14;
    bool is_camera = app->tab == TAB_CAMERA;
    bool selected = app->tab == TAB_OBJECTS ? app->object >= 0 : app->light >= 0;
    bool properties = is_camera || selected;
    bool finish = app->tab == TAB_OBJECTS && selected &&
                  app->scene.objects[app->object].editable_finish;
    bool light = app->tab == TAB_LIGHTS && selected;
    bool compact = h < 649;
    int action_y = compact ? 220 : 273;
    int shift = compact ? 69 : 0;
    place_control(app, app->list, x, 146, 314, compact ? 66 : 119, !is_camera);
    place_control(app, app->add, x, action_y, 153, 32, !is_camera);
    place_control(app, app->remove, x + 161, action_y, 153, 32, !is_camera);
    int start = is_camera ? 193 : 365 - shift;
    for (int i = 0; i < 3; ++i) {
        bool show_row = properties && (i < 2 || !is_camera);
        place_control(app, app->labels[i], x, start + i * 52 - 21, 314, 18, show_row);
        for (int j = 0; j < 3; ++j)
            place_control(app, app->fields[i * 3 + j], x + j * 107, start + i * 52,
                          100, 26, show_row);
    }
    place_control(app, app->labels[3], x, 500 - shift, 151, 18, finish);
    place_control(app, app->labels[4], x + (finish ? 161 : 0), 500 - shift, 151, 18, finish || light);
    place_control(app, app->finish, x, 521 - shift, 153, 160, finish);
    place_control(app, app->color, x + (finish ? 161 : 0), 520 - shift, finish ? 153 : 314, 30,
                  finish || light);
    place_control(app, app->apply, x, is_camera ? 317 : 566 - shift, 314, 34, properties);
    place_control(app, app->home, x, 363, 314, 32, is_camera);
    InvalidateRect(app->window, NULL, FALSE);
}

static void status_message(App *app, bool error, const wchar_t *text)
{
    wcsncpy(app->status, text, sizeof(app->status) / sizeof(*app->status) - 1);
    app->status[sizeof(app->status) / sizeof(*app->status) - 1] = L'\0';
    app->status_error = error;
    RECT strip = rect_at(app, 0, app->logical_height - 40, app->logical_width, 40);
    InvalidateRect(app->window, &strip, FALSE);
}

static void request_render(App *app)
{
    int quality = (int)SendMessageW(app->quality, CB_GETCURSEL, 0, 0);
    if (quality < 0 || quality > 2) quality = 0;
    EnableWindow(app->save, FALSE);
    app->serial = render_queue_submit(&app->queue, &app->scene,
                                     frame_widths[quality], frame_heights[quality]);
    status_message(app, false, L"Построение кадра…");
}

static void set_numbers(App *app, int start, Vec3 values)
{
    double components[] = {values.x, values.y, values.z};
    for (int i = 0; i < 3; ++i) {
        wchar_t value[40];
        swprintf(value, sizeof(value) / sizeof(*value), L"%.12g", components[i]);
        SetWindowTextW(app->fields[start + i], value);
    }
}

static void refresh_form(App *app)
{
    EnableWindow(app->remove, app->tab == TAB_OBJECTS ? app->object >= 0 : app->light >= 0);
    SetWindowTextW(app->labels[3], L"Материал");
    SetWindowTextW(app->labels[4], L"Цвет");
    if (app->tab == TAB_OBJECTS) {
        SetWindowTextW(app->add, L"+ Предмет");
        SetWindowTextW(app->labels[0], L"Положение XYZ, м");
        SetWindowTextW(app->labels[1], L"Поворот XYZ, °");
        SetWindowTextW(app->labels[2], L"Масштаб XYZ");
        if (app->object >= 0) {
            const Object *object = &app->scene.objects[app->object];
            set_numbers(app, 0, object->position);
            set_numbers(app, 3, object->rotation);
            set_numbers(app, 6, object->scale);
            SendMessageW(app->finish, CB_SETCURSEL, (WPARAM)object->finish, 0);
            app->draft_color = object->color;
        }
    } else if (app->tab == TAB_LIGHTS) {
        SetWindowTextW(app->add, L"+ Прожектор");
        SetWindowTextW(app->labels[0], L"Положение XYZ, м");
        SetWindowTextW(app->labels[1], L"Ось света XYZ");
        SetWindowTextW(app->labels[2], L"Сила света  /  Внутр. °  /  Внеш. °");
        if (app->light >= 0) {
            const Spotlight *light = &app->scene.lights[app->light];
            set_numbers(app, 0, light->position);
            set_numbers(app, 3, light->direction);
            set_numbers(app, 6, vec(light->intensity, light->inner, light->outer));
            app->draft_color = light->color;
        }
    } else {
        SetWindowTextW(app->labels[0], L"Положение камеры XYZ, м");
        SetWindowTextW(app->labels[1], L"Точка взгляда XYZ, м");
        set_numbers(app, 0, app->scene.camera.eye);
        set_numbers(app, 3, app->scene.camera.target);
    }
    InvalidateRect(app->color, NULL, TRUE);
    for (int i = 0; i < 3; ++i) InvalidateRect(app->tabs[i], NULL, TRUE);
    update_layout(app);
}

static void refresh_list(App *app)
{
    SendMessageW(app->list, LB_RESETCONTENT, 0, 0);
    int selected = -1;
    if (app->tab != TAB_CAMERA) {
        bool objects = app->tab == TAB_OBJECTS;
        size_t count = objects ? app->scene.object_count : app->scene.light_count;
        for (size_t i = 0; i < count; ++i) {
            wchar_t name[96];
            if (objects) {
                const Object *object = &app->scene.objects[i];
                swprintf(name, 96, L"%ls  ·  %u", model_names[object->model], object->id);
            } else {
                swprintf(name, 96, L"Прожектор  ·  %u", app->scene.lights[i].id);
            }
            SendMessageW(app->list, LB_ADDSTRING, 0, (LPARAM)name);
        }
        selected = objects ? app->object : app->light;
    }
    refresh_form(app);
    if (selected >= 0) SendMessageW(app->list, LB_SETCURSEL, (WPARAM)selected, 0);
}

static bool read_value(App *app, int field, double *value)
{
    wchar_t input[96];
    int length = GetWindowTextW(app->fields[field], input, 96);
    if (length <= 0 || length >= 95) return false;
    for (int i = 0; i < length; ++i)
        if (input[i] == L',') input[i] = L'.';
    wchar_t *tail;
    errno = 0;
    *value = wcstod(input, &tail);
    if (tail == input || errno == ERANGE || !isfinite(*value)) return false;
    while (iswspace(*tail)) ++tail;
    return *tail == L'\0';
}

static void field_error(App *app, int field, const wchar_t *message)
{
    status_message(app, true, message);
    SetFocus(app->fields[field]);
    SendMessageW(app->fields[field], EM_SETSEL, 0, -1);
}

static void apply_values(App *app)
{
    if (app->tab == TAB_OBJECTS && app->object < 0) return;
    if (app->tab == TAB_LIGHTS && app->light < 0) return;
    double v[9];
    int count = app->tab == TAB_CAMERA ? 6 : 9;
    for (int i = 0; i < count; ++i) {
        if (!read_value(app, i, &v[i])) {
            wchar_t message[132], label[56];
            GetWindowTextW(app->labels[i / 3], label, 56);
            const wchar_t *const light_fields[] = {L"Сила света", L"Внутренний полуугол",
                                                    L"Внешний полуугол"};
            if (app->tab == TAB_LIGHTS && i >= 6) {
                swprintf(message, 132, L"%ls требует конечного числа.", light_fields[i - 6]);
            } else {
                swprintf(message, 132, L"%ls, %lc. Введите конечное число.", label, L'X' + i % 3);
            }
            field_error(app, i, message);
            return;
        }
    }
    Vec3 a = vec(v[0], v[1], v[2]), b = vec(v[3], v[4], v[5]);
    if (app->tab == TAB_OBJECTS) {
        Object next = app->scene.objects[app->object];
        next.position = a;
        next.rotation = b;
        next.scale = vec(v[6], v[7], v[8]);
        for (int i = 6; i < 9; ++i) {
            if (v[i] <= 0) {
                field_error(app, i, L"По каждой оси масштаб должен быть больше нуля.");
                return;
            }
        }
        if (!geometry_valid(&app->library, &next)) {
            field_error(app, 6, L"Измените масштаб или положение. Вершины перестали образовывать грани.");
            return;
        }
        if (next.editable_finish) {
            LRESULT finish = SendMessageW(app->finish, CB_GETCURSEL, 0, 0);
            if (finish >= 0 && finish < FINISH_COUNT) next.finish = (Finish)finish;
            next.color = app->draft_color;
        }
        const Object *previous = &app->scene.objects[app->object];
        Vec3 dp = sub(next.position, previous->position);
        Vec3 dr = sub(next.rotation, previous->rotation);
        Vec3 ds = sub(next.scale, previous->scale);
        if (dp.x || dp.y || dp.z || dr.x || dr.y || dr.z || ds.x || ds.y || ds.z)
            ++app->scene.geometry_revision;
        app->scene.objects[app->object] = next;
    } else if (app->tab == TAB_LIGHTS) {
        Vec3 direction;
        if (!unit_vector(b, &direction)) {
            field_error(app, 3, L"Ось света должна быть ненулевым вектором.");
            return;
        }
        if (v[6] < 0) {
            field_error(app, 6, L"Сила света должна быть больше или равна нулю.");
            return;
        }
        if (v[7] < 0 || v[7] >= v[8] || v[8] >= 90 ||
            cos(v[7] * DEGREES) <= cos(v[8] * DEGREES)) {
            field_error(app, 7, L"Полууглы должны удовлетворять 0° ≤ внутренний < внешний < 90°.");
            return;
        }
        unsigned id = app->scene.lights[app->light].id;
        app->scene.lights[app->light] = (Spotlight){a, b, v[6], v[7], v[8], app->draft_color, id};
    } else {
        Camera next = {a, b, app->scene.camera.vertical_fov};
        if (!camera_valid(next)) {
            field_error(app, 3, L"Сместите точку взгляда. Камере нужны разные точки и наклон к вертикали.");
            return;
        }
        app->scene.camera = next;
    }
    app->edited = true;
    request_render(app);
}

static void choose_color(App *app)
{
    uint32_t rgb = app->draft_color;
    CHOOSECOLORW dialog = {.lStructSize = sizeof(dialog), .hwndOwner = app->window,
                          .rgbResult = RGB(rgb >> 16, rgb >> 8, rgb),
                          .lpCustColors = app->custom_colors,
                          .Flags = CC_FULLOPEN | CC_RGBINIT};
    if (ChooseColorW(&dialog)) {
        app->draft_color = (uint32_t)GetRValue(dialog.rgbResult) << 16 |
                           (uint32_t)GetGValue(dialog.rgbResult) << 8 |
                           (uint32_t)GetBValue(dialog.rgbResult);
        InvalidateRect(app->color, NULL, TRUE);
    }
}

static void save_frame(App *app)
{
    if (!app->frame || app->frame->serial != app->serial) return;
    wchar_t path[32768] = L"Сцена.png";
    OPENFILENAMEW dialog = {.lStructSize = sizeof(dialog), .hwndOwner = app->window,
        .lpstrFilter = L"Изображение PNG (*.png)\0*.png\0\0",
        .lpstrFile = path, .nMaxFile = sizeof(path) / sizeof(*path),
        .lpstrDefExt = L"png", .Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR};
    if (GetSaveFileNameW(&dialog)) {
        HRESULT result = png_save(app->frame, path);
        status_message(app, FAILED(result), FAILED(result) ?
                       L"Не удалось сохранить PNG. Проверьте путь и права на запись." : L"Кадр сохранён в PNG.");
    }
}

static void add_menu(App *app)
{
    if (app->tab == TAB_LIGHTS) {
        if (!scene_add_light(&app->scene)) {
            status_message(app, true, L"Достигнут предел количества прожекторов.");
            return;
        }
        app->light = (int)app->scene.light_count - 1;
    } else {
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        for (int i = MODEL_STAGE; i < MODEL_COUNT; ++i)
            AppendMenuW(menu, MF_STRING, ID_MODEL + i, model_names[i]);
        RECT anchor;
        GetWindowRect(app->add, &anchor);
        UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_NONOTIFY,
                                      anchor.left, anchor.bottom, 0, app->window, NULL);
        DestroyMenu(menu);
        if (!command) return;
        if (!scene_add_object(&app->scene, (Model)(command - ID_MODEL))) {
            status_message(app, true, L"Достигнут предел количества предметов.");
            return;
        }
        app->object = (int)app->scene.object_count - 1;
    }
    app->edited = true;
    refresh_list(app);
    request_render(app);
}

static void remove_selected(App *app)
{
    if (app->tab == TAB_OBJECTS && app->object >= 0) {
        scene_remove_object(&app->scene, (size_t)app->object);
        if (app->object >= (int)app->scene.object_count) --app->object;
    } else if (app->tab == TAB_LIGHTS && app->light >= 0) {
        scene_remove_light(&app->scene, (size_t)app->light);
        if (app->light >= (int)app->scene.light_count) --app->light;
    } else {
        return;
    }
    app->edited = true;
    refresh_list(app);
    request_render(app);
}

static void camera_changed(App *app)
{
    app->edited = true;
    if (app->tab == TAB_CAMERA) {
        set_numbers(app, 0, app->scene.camera.eye);
        set_numbers(app, 3, app->scene.camera.target);
    }
    request_render(app);
}

static void command(App *app, int id, int notification)
{
    switch (id) {
        case ID_OBJECTS: case ID_LIGHTS: case ID_CAMERA:
            app->tab = (enum Tab)(id - ID_OBJECTS);
            refresh_list(app);
            break;
        case ID_LIST:
            if (notification == LBN_SELCHANGE) {
                int selected = (int)SendMessageW(app->list, LB_GETCURSEL, 0, 0);
                if (app->tab == TAB_OBJECTS) app->object = selected;
                else app->light = selected;
                refresh_form(app);
            }
            break;
        case ID_ADD: add_menu(app); break;
        case ID_DELETE: remove_selected(app); break;
        case ID_COLOR: choose_color(app); break;
        case ID_APPLY: apply_values(app); break;
        case ID_SAVE: save_frame(app); break;
        case ID_QUALITY:
            if (notification == CBN_SELCHANGE) request_render(app);
            break;
        case ID_CAMERA_HOME:
            app->scene.camera = camera_default();
            camera_changed(app);
            break;
        case ID_PRESET: {
            if (app->edited &&
                MessageBoxW(app->window, L"Заменить текущую сцену исходной демонстрационной композицией?",
                            L"Демо-сцена", MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2) != IDYES) break;
            uint64_t revision = app->scene.geometry_revision;
            scene_demo(&app->scene);
            app->scene.geometry_revision = revision + 1;
            app->edited = false;
            app->object = 6;
            app->light = 0;
            refresh_list(app);
            request_render(app);
            break;
        }
    }
}

static void orbit_move(App *app, int x, int y)
{
    int dx = x - app->orbit_start.x, dy = y - app->orbit_start.y;
    if (!app->dragged && abs(dx) + abs(dy) < px(app, 4)) return;
    app->dragged = true;
    Vec3 delta = sub(app->orbit_camera.eye, app->orbit_camera.target);
    double radius = hypot(hypot(delta.x, delta.y), delta.z);
    if (!isfinite(radius)) return;
    double horizontal = atan2(delta.y, delta.x) - dx * (96.0 / app->dpi) * 0.008;
    double vertical = atan2(delta.z, hypot(delta.x, delta.y)) + dy * (96.0 / app->dpi) * 0.008;
    vertical = fmax(-86 * DEGREES, fmin(86 * DEGREES, vertical));
    Vec3 offset = mul(vec(cos(horizontal) * cos(vertical), sin(horizontal) * cos(vertical),
                          sin(vertical)), radius);
    Camera camera = app->orbit_camera;
    camera.eye = add(camera.target, offset);
    if (camera_valid(camera)) {
        app->scene.camera = camera;
        camera_changed(app);
    }
}

static void viewport_click(App *app, POINT point)
{
    if (!app->frame || app->frame->serial != app->serial || !PtInRect(&app->picture, point)) return;
    double u = (double)(point.x - app->picture.left) / (app->picture.right - app->picture.left);
    double v = (double)(point.y - app->picture.top) / (app->picture.bottom - app->picture.top);
    size_t index;
    if (scene_pick(&app->library, &app->scene, u, v,
                   (double)app->frame->width / app->frame->height, &index)) {
        app->tab = TAB_OBJECTS;
        app->object = (int)index;
        refresh_list(app);
    }
}

static void zoom_camera(App *app, WPARAM wparam, LPARAM lparam)
{
    POINT point = {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    ScreenToClient(app->window, &point);
    if (!PtInRect(&app->picture, point)) return;
    Camera camera = app->scene.camera;
    Vec3 offset = sub(camera.eye, camera.target);
    double distance = hypot(hypot(offset.x, offset.y), offset.z);
    double scale = pow(0.86, (double)GET_WHEEL_DELTA_WPARAM(wparam) / WHEEL_DELTA);
    if (isfinite(distance) && distance * scale >= 0.24 && distance * scale <= 10000.0) {
        camera.eye = add(camera.target, mul(offset, scale));
        if (camera_valid(camera)) {
            app->scene.camera = camera;
            camera_changed(app);
        }
    }
}

static void fill(HDC dc, const RECT *rect, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FillRect(dc, rect, GetStockObject(DC_BRUSH));
}

static void outline(HDC dc, const RECT *rect, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FrameRect(dc, rect, GetStockObject(DC_BRUSH));
}

static void draw_text(HDC dc, HFONT font, COLORREF color, const wchar_t *text,
                      RECT rect, UINT align)
{
    HGDIOBJ old_font = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX |
              DT_END_ELLIPSIS | align);
    SelectObject(dc, old_font);
}

static void draw_button(App *app, DRAWITEMSTRUCT *item)
{
    bool disabled = (item->itemState & ODS_DISABLED) != 0;
    bool pressed = (item->itemState & ODS_SELECTED) != 0;
    bool tab = item->CtlID >= ID_OBJECTS && item->CtlID <= ID_CAMERA;
    bool active = tab && (int)item->CtlID - ID_OBJECTS == (int)app->tab;
    bool primary = item->CtlID == ID_SAVE || item->CtlID == ID_APPLY;
    COLORREF bg = input_color, fg = text_color, edge = border_color;
    if (tab && !active) { bg = panel_color; fg = subtle_color; edge = panel_color; }
    if (active) { fg = accent_color; edge = RGB(117, 92, 63); }
    if (primary && !disabled) {
        bg = pressed ? RGB(224, 159, 85) : accent_color;
        fg = RGB(37, 27, 21);
        edge = bg;
    } else if (disabled) {
        fg = RGB(123, 135, 153);
    } else if (pressed) {
        bg = RGB(51, 65, 83);
    }
    RECT rect = item->rcItem;
    fill(item->hDC, &rect, bg);
    outline(item->hDC, &rect, edge);
    wchar_t text[64];
    GetWindowTextW(item->hwndItem, text, 64);
    if (item->CtlID == ID_COLOR) {
        uint32_t color = app->draft_color;
        RECT swatch = {rect.left + px(app, 9), rect.top + px(app, 7),
                       rect.left + px(app, 27), rect.bottom - px(app, 7)};
        fill(item->hDC, &swatch, RGB(color >> 16, color >> 8, color));
        outline(item->hDC, &swatch, RGB(149, 161, 177));
        swprintf(text, 64, L"#%06X", (unsigned)color);
        rect.left += px(app, 36);
        draw_text(item->hDC, app->font, fg, text, rect, DT_LEFT);
    } else {
        draw_text(item->hDC, app->medium, fg, text, rect, DT_CENTER);
    }
    if (item->itemState & ODS_FOCUS) {
        RECT focus = item->rcItem;
        InflateRect(&focus, -px(app, 3), -px(app, 3));
        DrawFocusRect(item->hDC, &focus);
    }
}

static void draw_combo(App *app, DRAWITEMSTRUCT *item)
{
    bool selected = (item->itemState & ODS_SELECTED) != 0;
    RECT rect = item->rcItem;
    fill(item->hDC, &rect, selected ? RGB(57, 73, 94) : input_color);
    if (item->itemID != (UINT)-1) {
        wchar_t value[40] = {0};
        SendMessageW(item->hwndItem, CB_GETLBTEXT, item->itemID, (LPARAM)value);
        rect.left += px(app, 6);
        rect.right -= px(app, 3);
        draw_text(item->hDC, app->font, text_color, value, rect, DT_LEFT);
    }
}

static void paint(App *app, HDC dc)
{
    int w = app->logical_width, h = app->logical_height, x = app->side_x;
    RECT client;
    GetClientRect(app->window, &client);
    fill(dc, &client, background_color);
    if (w >= 700 && h >= 450) {
        RECT mark = rect_at(app, 24, 28, 4, 27);
        fill(dc, &mark, accent_color);
        draw_text(dc, app->title, text_color, L"Сценограф", rect_at(app, 39, 20, 200, 39), DT_LEFT);
        RECT side = rect_at(app, x, 85, 342, h - 132);
        fill(dc, &side, panel_color);
        outline(dc, &side, border_color);
        fill(dc, &app->viewport, panel_color);
        outline(dc, &app->viewport, border_color);
        draw_text(dc, app->medium, text_color, L"Вид из камеры",
                  rect_at(app, 38, 98, 185, 26), DT_LEFT);
        if (x >= 720) {
            draw_text(dc, app->caption, subtle_color, L"Перетаскивание — обзор   ·   Колесо — приближение",
                      rect_at(app, x - 451, 99, 421, 24), DT_RIGHT);
        }
        RECT image = app->picture;
        fill(dc, &image, RGB(16, 20, 27));
        if (app->frame) {
            const Frame *frame = app->frame;
            BITMAPINFO dib = {0};
            dib.bmiHeader.biSize = sizeof(dib.bmiHeader);
            dib.bmiHeader.biWidth = frame->width;
            dib.bmiHeader.biHeight = -frame->height;
            dib.bmiHeader.biPlanes = 1;
            dib.bmiHeader.biBitCount = 32;
            dib.bmiHeader.biCompression = BI_RGB;
            SetStretchBltMode(dc, HALFTONE);
            SetBrushOrgEx(dc, 0, 0, NULL);
            StretchDIBits(dc, image.left, image.top, image.right - image.left,
                          image.bottom - image.top, 0, 0, frame->width, frame->height,
                          frame->pixels, &dib, DIB_RGB_COLORS, SRCCOPY);
        } else {
            draw_text(dc, app->font, subtle_color, L"Построение первого кадра…", image, DT_CENTER);
        }
        outline(dc, &image, border_color);
        int heading_y = app->tab == TAB_CAMERA ? 143 : (h < 649 ? 253 : 315);
        const wchar_t *heading = L"Камера";
        const wchar_t *note = NULL;
        if (app->tab == TAB_OBJECTS) {
            if (app->object >= 0) {
                const Object *object = &app->scene.objects[app->object];
                heading = model_names[object->model];
                if (!object->editable_finish) note = L"Материал задан встроенной моделью.";
            } else {
                heading = L"Выберите или добавьте предмет";
            }
        } else if (app->tab == TAB_LIGHTS) {
            heading = app->light >= 0 ? L"Параметры прожектора" : L"Выберите или добавьте прожектор";
        }
        draw_text(dc, app->medium, text_color, heading, rect_at(app, x + 14, heading_y, 314, 22), DT_LEFT);
        if (note)
            draw_text(dc, app->caption, subtle_color, note,
                      rect_at(app, x + 14, h < 649 ? 449 : 518, 314, 25), DT_LEFT);
        if (app->tab == TAB_CAMERA)
            draw_text(dc, app->caption, subtle_color, L"Угол обзора по вертикали 33°",
                      rect_at(app, x + 14, 277, 314, 20), DT_LEFT);
        draw_text(dc, app->caption, app->status_error ? RGB(255, 164, 151) : subtle_color,
                  app->status, rect_at(app, 24, h - 39, w - 260, 31), DT_LEFT);
        wchar_t counts[90];
        swprintf(counts, 90, L"Предметов %u   ·   Прожекторов %u",
                 (unsigned)app->scene.object_count, (unsigned)app->scene.light_count);
        draw_text(dc, app->caption, subtle_color, counts, rect_at(app, w - 245, h - 39, 221, 31), DT_RIGHT);
    }
}

static HFONT create_font(App *app, int height, int weight)
{
    return CreateFontW(-px(app, height), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

static bool init_controls(App *app)
{
    app->font = create_font(app, 15, FW_NORMAL);
    app->medium = create_font(app, 15, FW_SEMIBOLD);
    app->title = create_font(app, 25, FW_SEMIBOLD);
    app->caption = create_font(app, 13, FW_NORMAL);
    app->panel_brush = CreateSolidBrush(panel_color);
    app->input_brush = CreateSolidBrush(input_color);
    app->tabs[0] = button(app, L"Предметы", ID_OBJECTS);
    app->tabs[1] = button(app, L"Свет", ID_LIGHTS);
    app->tabs[2] = button(app, L"Камера", ID_CAMERA);
    app->preset = button(app, L"Демо-сцена", ID_PRESET);
    app->save = button(app, L"Сохранить PNG", ID_SAVE);
    DWORD combo_styles = WS_TABSTOP | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS;
    app->quality = control(app, L"COMBOBOX", L"", combo_styles, ID_QUALITY);
    const wchar_t *const quality_names[] = {L"640 × 360", L"960 × 540", L"1600 × 900"};
    for (int i = 0; i < 3; ++i)
        SendMessageW(app->quality, CB_ADDSTRING, 0, (LPARAM)quality_names[i]);
    SendMessageW(app->quality, CB_SETCURSEL, 0, 0);
    app->list = control(app, L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY |
                        LBS_NOINTEGRALHEIGHT, ID_LIST);
    app->add = button(app, L"+ Предмет", ID_ADD);
    app->remove = button(app, L"Удалить", ID_DELETE);
    app->finish = control(app, L"COMBOBOX", L"", combo_styles, ID_FINISH);
    for (int i = 0; i < FINISH_COUNT; ++i)
        SendMessageW(app->finish, CB_ADDSTRING, 0, (LPARAM)finish_names[i]);
    app->color = button(app, L"Цвет", ID_COLOR);
    app->apply = button(app, L"Применить", ID_APPLY);
    app->home = button(app, L"Вернуть исходный ракурс", ID_CAMERA_HOME);
    for (int i = 0; i < 5; ++i)
        app->labels[i] = control(app, L"STATIC", L"", SS_LEFT, 0);
    for (int i = 0; i < 9; ++i) {
        app->fields[i] = control(app, L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL,
                                 ID_FIELD + i);
        SendMessageW(app->fields[i], EM_SETLIMITTEXT, 94, 0);
        SendMessageW(app->fields[i], EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                     MAKELPARAM(px(app, 6), px(app, 6)));
    }
    for (int i = 0; i < 3; ++i) if (!app->tabs[i]) return false;
    for (int i = 0; i < 5; ++i) if (!app->labels[i]) return false;
    for (int i = 0; i < 9; ++i) if (!app->fields[i]) return false;
    return app->preset && app->save && app->quality && app->list && app->add && app->remove &&
           app->finish && app->color && app->apply && app->home;
}

static void free_window(App *app)
{
    if (app->queue_ready) render_queue_stop(&app->queue);
    frame_free(app->frame);
    DeleteObject(app->font);
    DeleteObject(app->medium);
    DeleteObject(app->title);
    DeleteObject(app->caption);
    DeleteObject(app->panel_brush);
    DeleteObject(app->input_brush);
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    App *app = (App *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        app = ((CREATESTRUCTW *)lparam)->lpCreateParams;
        app->window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)app);
    }
    if (!app) return DefWindowProcW(window, message, wparam, lparam);
    switch (message) {
        case WM_CREATE:
            if (!init_controls(app)) return -1;
            app->queue_ready = render_queue_start(&app->queue, window, &app->library);
            if (!app->queue_ready) return -1;
            refresh_list(app);
            request_render(app);
            return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO *limit = (MINMAXINFO *)lparam;
            RECT size = {0, 0, px(app, 850), px(app, 587)};
            AdjustWindowRectEx(&size, WS_OVERLAPPEDWINDOW, FALSE, WS_EX_CONTROLPARENT);
            limit->ptMinTrackSize = (POINT){size.right - size.left, size.bottom - size.top};
            return 0;
        }
        case WM_SIZE:
            if (wparam != SIZE_MINIMIZED) update_layout(app);
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            paint(app, BeginPaint(window, &ps));
            EndPaint(window, &ps);
            return 0;
        }
        case WM_PRINTCLIENT: paint(app, (HDC)wparam); return 0;
        case WM_DRAWITEM: {
            DRAWITEMSTRUCT *item = (DRAWITEMSTRUCT *)lparam;
            if (item->CtlType == ODT_BUTTON) draw_button(app, item);
            else if (item->CtlType == ODT_COMBOBOX) draw_combo(app, item);
            else break;
            return TRUE;
        }
        case WM_MEASUREITEM: {
            MEASUREITEMSTRUCT *item = (MEASUREITEMSTRUCT *)lparam;
            if (item->CtlType != ODT_COMBOBOX) break;
            item->itemHeight = px(app, 22);
            return TRUE;
        }
        case WM_CTLCOLORSTATIC:
            SetTextColor((HDC)wparam, subtle_color);
            SetBkMode((HDC)wparam, TRANSPARENT);
            return (LRESULT)app->panel_brush;
        case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX:
            SetTextColor((HDC)wparam, text_color);
            SetBkColor((HDC)wparam, input_color);
            return (LRESULT)app->input_brush;
        case WM_COMMAND:
            command(app, LOWORD(wparam), HIWORD(wparam));
            return 0;
        case WM_FRAME_READY: {
            Frame *frame = (Frame *)lparam;
            if ((LONG)wparam != app->serial) {
                frame_free(frame);
            } else if (!frame) {
                status_message(app, true, L"Не удалось построить кадр. Попробуйте уменьшить разрешение.");
            } else {
                frame_free(app->frame);
                app->frame = frame;
                wchar_t message_text[130];
                swprintf(message_text, 130, L"Кадр %d × %d   ·   %.0f мс", frame->width,
                         frame->height, frame->milliseconds);
                status_message(app, frame->coincident_light, frame->coincident_light ?
                    L"Один из источников совпал с точкой поверхности. Вклад в этой точке пропущен." : message_text);
                EnableWindow(app->save, TRUE);
                InvalidateRect(window, &app->picture, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            POINT point = {GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
            if (PtInRect(&app->picture, point)) {
                app->orbit_start = point;
                app->orbit_camera = app->scene.camera;
                app->orbiting = true;
                app->dragged = false;
                SetCapture(window);
            }
            return 0;
        }
        case WM_MOUSEMOVE:
            if (app->orbiting) orbit_move(app, GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
            return 0;
        case WM_LBUTTONUP:
            if (app->orbiting) {
                app->orbiting = false;
                ReleaseCapture();
                if (!app->dragged) viewport_click(app, (POINT){GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)});
            }
            return 0;
        case WM_CAPTURECHANGED: app->orbiting = false; return 0;
        case WM_MOUSEWHEEL: zoom_camera(app, wparam, lparam); return 0;
        case WM_DESTROY: free_window(app); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static int parse_dimension(const wchar_t *argument)
{
    wchar_t *tail;
    long value = wcstol(argument, &tail, 10);
    return tail != argument && *tail == 0 && value > 0 && value <= 4096 ? (int)value : 0;
}

static int render_command(int argc, wchar_t **argv)
{
    if ((argc != 3 && argc != 5) || wcscmp(argv[1], L"--render") != 0) return 2;
    int width = argc == 5 ? parse_dimension(argv[3]) : 960;
    int height = argc == 5 ? parse_dimension(argv[4]) : 540;
    if (!width || !height) return 2;
    ModelLibrary library;
    if (!models_init(&library)) return 3;
    RenderRequest request = {.width = width, .height = height};
    scene_demo(&request.scene);
    World world = {0};
    Frame *frame = NULL;
    if (world_prepare(&world, &library, &request.scene))
        frame = frame_render(&world, &request, NULL);
    int result = frame && SUCCEEDED(png_save(frame, argv[2])) ? 0 : 3;
    frame_free(frame);
    world_free(&world);
    models_free(&library);
    return result;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR command_line, int show)
{
    (void)previous;
    (void)command_line;
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(com)) return 3;
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc > 1) {
        int result = render_command(argc, argv);
        LocalFree(argv);
        CoUninitialize();
        return result;
    }
    LocalFree(argv);

    SetProcessDPIAware();
    HDC screen = GetDC(NULL);
    App app = {.object = 6, .light = 0, .dpi = screen ? GetDeviceCaps(screen, LOGPIXELSX) : 96};
    if (screen) ReleaseDC(NULL, screen);
    WNDCLASSEXW klass = {.cbSize = sizeof(klass), .lpfnWndProc = window_proc,
                         .hInstance = instance, .hCursor = LoadCursorW(NULL, IDC_ARROW),
                         .hIcon = LoadIconW(NULL, IDI_APPLICATION), .lpszClassName = app_class};
    if (!RegisterClassExW(&klass) || !models_init(&app.library)) {
        MessageBoxW(NULL, L"Не удалось подготовить модели или окно приложения.",
                    L"Сценограф", MB_ICONERROR);
        CoUninitialize();
        return 3;
    }
    scene_demo(&app.scene);
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    RECT size = {0, 0, px(&app, 1200), px(&app, 710)};
    DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&size, style, FALSE, WS_EX_CONTROLPARENT);
    int w = size.right - size.left, h = size.bottom - size.top;
    if (w > work.right - work.left) w = work.right - work.left;
    if (h > work.bottom - work.top) h = work.bottom - work.top;
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT, app_class, L"Сценограф",
                                  style, work.left + (work.right - work.left - w) / 2,
                                  work.top + (work.bottom - work.top - h) / 2,
                                  w, h, NULL, NULL, instance, &app);
    if (!window) {
        MessageBoxW(NULL, L"Не удалось запустить редактор сцены.", L"Сценограф", MB_ICONERROR);
        models_free(&app.library);
        CoUninitialize();
        return 3;
    }
    ShowWindow(window, show);
    MSG msg = {0};
    int result;
    while ((result = GetMessageW(&msg, NULL, 0, 0)) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN &&
            GetDlgCtrlID(GetFocus()) >= ID_FIELD && GetDlgCtrlID(GetFocus()) <= ID_FIELD + 8) {
            apply_values(&app);
        } else if (!IsDialogMessageW(window, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    models_free(&app.library);
    CoUninitialize();
    return result < 0 ? 3 : (int)msg.wParam;
}
