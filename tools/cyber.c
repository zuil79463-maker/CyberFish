#define _WIN32_WINNT 0x0601
#define UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <time.h>
#include <stdlib.h>
#include "saves.h"
#include "render/renderer.h"
static Game g;
static bool swapping;
static Food food;
static const WCHAR *species[] = {L"蓝吊鱼",   L"小丑鱼", L"黄吊鱼", L"水母", L"绿吊鱼",
                                 L"斑马异型", L"斗鱼",   L"飞角鱼", L"海龟", L"海马",
                                 L"金鱼",     L"狮子鱼", L"蝶鱼"};
static const WCHAR *traits[] = {L"活泼", L"温和", L"胆小", L"好奇", L"独立"};
static const WCHAR *diet[] = {L"普通", L"营养", L"健康"};
enum { TANK, LIST, SHOP, BOXPAGE, PAIR, PROFILE, MODEL, RENAME };
static int page, selected, first = -1, meal, angle, down, dx, base;
static bool menu = true, testing;
static int64_t offset;
static uint64_t now, hide, until, last, save_at;
static WCHAR note[96], editing[17];
static DWORD image[HEIGHT][WIDTH];
static HDC screen;
static HFONT normal, title, small;
static const COLORREF white = RGB(234, 246, 255), muted = RGB(153, 184, 205),
                      mint = RGB(93, 235, 204), navy = RGB(14, 28, 43);
static struct {
    RECT r;
    int id;
} buttons[48];
static int count;
static void band(int x, int y, int w, int h, const uint8_t *b) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++, b += 3)
            image[y + j][x + i] = (b[0] << 16) | (b[1] << 8) | b[2];
}
static void notice(const char *s) {
    MultiByteToWideChar(CP_UTF8, 0, s, -1, note, 96);
    until = now + 2600;
}
static void save(void) {
    if (!write_save(&g))
        notice("保存失败，请检查磁盘权限");
    save_at = now + 300000;
}
static void show(int p) {
    if (page == MODEL || p == MODEL) {
        memset(image, 0, sizeof image);
        reset_damage();
    }
    page = p;
    menu = true;
    hide = now + 5000;
    count = 0;
    down = 0;
    if (p == PAIR)
        first = -1;
}
static void frame(HWND w) {
    now = GetTickCount64();
    int ms = (int)min(100ULL, now - last);
    last = now;
    bool dirty = advance(&g, (int64_t)time(NULL) + offset);
    int x = 0, y = 0;
    if (GetForegroundWindow() == w && page == TANK) {
        x = ((GetKeyState(VK_RIGHT) < 0) - (GetKeyState(VK_LEFT) < 0)) * 30000;
        y = ((GetKeyState(VK_DOWN) < 0) - (GetKeyState(VK_UP) < 0)) * 30000;
    }
    if (swim(&g, &food, ms, (MotionInput){x, y, true}))
        dirty = true;
    if (dirty || now >= save_at)
        save();
    if (page == TANK) {
        if (now >= hide)
            menu = false;
        render_aquarium(&g.tank, band);
    } else if (page == MODEL) {
        if (!down)
            angle = (angle + ms * 15) % 360000;
        render_fish(g.pet[selected].species, angle, (uint32_t)now, 256, band);
    }
    InvalidateRect(w, NULL, FALSE);
}
static void rect(int x, int y, int w, int h, COLORREF color, int r) {
    HGDIOBJ pen = SelectObject(screen, GetStockObject(NULL_PEN)),
            brush = SelectObject(screen, GetStockObject(DC_BRUSH));
    SetDCBrushColor(screen, color);
    RoundRect(screen, x, y, x + w + 1, y + h + 1, r, r);
    SelectObject(screen, brush);
    SelectObject(screen, pen);
}
static void label(int x, int y, int w, int h, HFONT font, COLORREF c, bool center, const WCHAR *fmt,
                  ...) {
    WCHAR s[180];
    va_list ap;
    va_start(ap, fmt);
    vswprintf(s, 180, fmt, ap);
    va_end(ap);
    RECT r = {x, y, x + w, y + h};
    SelectObject(screen, font);
    SetTextColor(screen, c);
    DrawTextW(screen, s, -1, &r,
              DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX |
                  (center ? DT_CENTER : DT_LEFT));
}
static void button(int x, int y, int width, int id, const WCHAR *s, bool active) {
    buttons[count].r = (RECT){x, y, x + width, y + 54};
    buttons[count++].id = id;
    rect(x, y, width, 54, active ? mint : RGB(26, 48, 68), 16);
    label(x, y, width, 54, normal, active ? navy : white, true, L"%ls", s);
}
static const WCHAR *name(Pet *p) { return p->name[0] ? (WCHAR *)p->name : species[p->species]; }
static void draw(void) {
    count = 0;
    SetBkMode(screen, TRANSPARENT);
    if (page == TANK || page == MODEL) {
        BITMAPINFO bi = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER),
                                       .biWidth = WIDTH,
                                       .biHeight = -HEIGHT,
                                       .biPlanes = 1,
                                       .biBitCount = 32}};
        StretchDIBits(screen, 0, 0, 960, 640, 0, 0, WIDTH, HEIGHT, image, &bi, DIB_RGB_COLORS,
                      SRCCOPY);
        if (page == MODEL) {
            button(30, 26, 116, 1, L"返回", false);
            return;
        }
        for (int k = 0; k < 5; k++)
            for (int i = 0; i < GRAINS; i++) {
                Grain z = food.batch[k].grain[i];
                if (z.live)
                    rect((z.x - g.tank.camera.x / UNIT) * 2 - 4,
                         (z.y - g.tank.camera.y / UNIT) * 2 - 4, 8, 8, RGB(255, 204, 100), 8);
            }
        // Leave the aquarium unobstructed unless every pet has left the viewport.
        int nearest = 0, distance = INT_MAX;
        bool visible = false;
        for (int i = 0; i < g.tank.count; i++) {
            const FishInstance *f = g.tank.fish + i;
            int x = (f->x - g.tank.camera.x) / UNIT;
            int y = (f->y - g.tank.camera.y) / UNIT;
            if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT)
                visible = true;
            int d = abs(x - WIDTH / 2) + abs(y - HEIGHT / 2);
            if (d < distance) {
                nearest = i;
                distance = d;
            }
        }
        if (!visible)
            button(363, 290, 234, 200 + nearest, L"定位最近的宠物", false);
        if (menu) {
            label(32, 16, 350, 46, title, white, false, L"CyberFish");
            label(32, 60, 620, 32, small, muted, false,
                  L"方向键移动视角   ·   双击投喂   ·   点击宠物查看资料");
            label(650, 17, 290, 44, normal, mint, true, L"%d / 13 只     %d 金币", g.tank.count,
                  g.coins);
            const WCHAR *bar[] = {L"投喂", L"宠物", L"商店", L"繁殖", L"收纳"};
            for (int i = 0; i < 5; i++)
                button(32 + i * 181, 555, 170, 2 + i, bar[i], i == 0);
            label(32, 509, 900, 36, small, muted, false, L"%ls鱼食    营养 × %d    健康 × %d",
                  diet[meal], g.stock[1], g.stock[2]);
        }
    } else {
        rect(0, 0, 960, 640, RGB(7, 16, 27), 0);
        const WCHAR *head[] = {L"",         L"我的宠物", L"水族商店", L"收纳箱",
                               L"繁殖中心", L"宠物资料", L"",         L"修改昵称"};
        label(38, 24, 400, 54, title, white, false, L"%ls", head[page]);
        label(520, 24, 250, 54, normal, mint, true, L"%d 金币", g.coins);
        button(794, 24, 130, 1, L"返回", false);
        if (page == PROFILE) {
            Pet *p = g.pet + selected;
            label(42, 112, 870, 56, title, mint, false, L"%ls   ·   Lv.%d", name(p), level(p));
            label(42, 173, 880, 40, normal, muted, false,
                  L"%ls    #%04u     %ls    %d 天 %d 小时    %d XP", species[p->species], p->uid,
                  traits[p->trait], (int)(p->age / DAY), (int)(p->age / 3600 % 24), p->xp);
            int data[] = {p->full, p->health, p->mood, p->bond};
            const WCHAR *attr[] = {L"饱食", L"健康", L"心情", L"亲密"};
            for (int j = 0; j < 4; j++) {
                int x = 44 + j % 2 * 448, y = 235 + j / 2 * 94;
                label(x, y, 382, 44, normal, white, false, L"%ls   %d / 100", attr[j], data[j]);
                rect(x, y + 50, 386, 9, navy, 8);
                if (data[j])
                    rect(x, y + 50, data[j] * 386 / 100, 9, mint, 8);
            }
            label(44, 435, 890, 40, small, muted, false,
                  L"亲代编号   %u / %u      繁殖冷却   %d 分钟", p->parents[0], p->parents[1],
                  (int)(max(0LL, p->cooldown - g.stamp) + 59) / 60);
            button(42, 530, 200, 7, L"定位", true);
            button(262, 530, 200, 8, L"3D 观赏", false);
            button(482, 530, 200, 9, L"收纳", false);
            button(702, 530, 200, 10, L"改名", false);
            if (g.stored)
                button(735, 422, 165, 12, L"交换宠物", false);
        } else if (page == RENAME) {
            label(44, 136, 880, 50, normal, muted, false, L"键入新名称，回车确认，留空恢复品种名");
            label(44, 240, 880, 70, title, mint, false, L"%ls_", editing);
            button(44, 365, 200, 11, L"确认", true);
        } else {
            int n = page == SHOP ? SPECIES : page == BOXPAGE ? g.stored : g.tank.count;
            if (page == PAIR) {
                if (g.hatch)
                    label(38, 92, 890, 40, normal, mint, false, L"%ls孵化中，剩余 %d 分钟",
                          species[g.embryo], (int)(g.hatch - g.stamp + 59) / 60);
                else
                    label(38, 92, 890, 40, small, muted, false,
                          L"选择同种两只   ·   21 级且满 14 天   ·   健康 70   ·   饱食 60   ·   "
                          L"50 金币");
            } else
                label(38, 92, 890, 40, small, muted, false, L"%ls",
                      page == SHOP
                          ? L"点击购买幼体，每只 100 金币。下方可选鱼食，消耗完后再次点击补货。"
                      : page == BOXPAGE ? (swapping ? L"选择一只收纳中的宠物，与当前宠物交换。"
                                                    : L"点击放回鱼缸，收纳期间停止成长和消耗。")
                                        : L"点击宠物查看属性、定位或收纳。");
            for (int i = 0; i < n; i++) {
                int j = page == BOXPAGE ? g.tank.count + i : i;
                WCHAR line[70];
                if (page == SHOP)
                    swprintf(line, 70, L"%ls    100", species[i]);
                else
                    swprintf(line, 70, L"#%u  %.8ls  Lv.%d", g.pet[j].uid, name(g.pet + j),
                             level(g.pet + j));
                button(38 + (i % 3) * 300, 151 + i / 3 * 72, 282, 100 + i, line,
                       page == PAIR && first == i);
            }
            if (page == SHOP) {
                button(38, 536, 282, 20, L"普通  ·  免费", meal == 0);
                button(338, 536, 282, 21, L"营养  ·  20 币 / 10 份", meal == 1);
                button(638, 536, 282, 22, L"健康  ·  30 币 / 10 份", meal == 2);
            }
            if (!n)
                label(38, 224, 880, 80, title, muted, true, L"收纳箱为空");
        }
    }
    if (now < until) {
        rect(237, 105, 486, 52, RGB(23, 64, 72), 18);
        label(237, 105, 486, 52, small, white, true, L"%ls", note);
    }
}
static void action(int id) {
    const char *err = NULL;
    if (id == 1) {
        show(page == MODEL || page == RENAME ? PROFILE : TANK);
        return;
    }
    if (id == 2) {
        if (!feed(&g, &food, g.tank.camera.x / UNIT + WIDTH / 2, g.tank.camera.y / UNIT + 90, meal))
            notice("投喂间隔为 3 秒");
        else {
            if (meal && !g.stock[meal])
                meal = 0;
            menu = false;
            save();
        }
        return;
    }
    if (id == 12) {
        swapping = true;
        show(BOXPAGE);
        return;
    }
    if (id >= 3 && id <= 6) {
        swapping = false;
        show((int[]){LIST, SHOP, PAIR, BOXPAGE}[id - 3]);
        return;
    }
    if (id >= 200) {
        selected = id - 200;
        id = 7;
    }
    if (id == 7) {
        FishInstance *f = g.tank.fish + selected;
        g.tank.camera = (Camera){.x = max(0, min(f->x - WIDTH * UNIT / 2, WIDTH * UNIT)),
                                 .y = max(0, min(f->y - HEIGHT * UNIT / 2, HEIGHT * UNIT))};
        show(TANK);
        menu = false;
        return;
    }
    if (id == 8) {
        angle = 0;
        show(MODEL);
        return;
    }
    if (id == 9) {
        err = transfer(&g, selected);
        if (!err)
            show(LIST);
    }
    if (id == 10) {
        editing[0] = 0;
        show(RENAME);
        return;
    }
    if (id == 11) {
        wcscpy((WCHAR *)g.pet[selected].name, editing);
        show(PROFILE);
    }
    if (id >= 20 && id <= 22) {
        int k = id - 20, cost = k == 1 ? 20 : 30;
        if (k && !g.stock[k]) {
            if (g.coins < cost) {
                notice("金币不足");
                return;
            }
            g.coins -= cost;
            g.stock[k] = 10;
        }
        meal = k;
    }
    if (id >= 100) {
        int i = id - 100;
        if (page == LIST) {
            selected = i;
            show(PROFILE);
            return;
        }
        if (page == SHOP)
            err = buy(&g, i);
        if (page == BOXPAGE) {
            if (swapping) {
                if (!swap_pet(&g, selected, i))
                    err = "交换失败";
                else
                    show(PROFILE);
            } else
                err = transfer(&g, i + g.tank.count);
        }
        if (page == PAIR) {
            if (first < 0) {
                first = i;
                return;
            }
            err = breed(&g, first, i);
            first = -1;
        }
    }
    if (err)
        notice(err);
    else {
        notice("已更新");
        save();
    }
}
static int width = 960, height = 640, left, top;
static void click(int x, int y) {
    POINT pt = {x, y};
    hide = now + 5000;
    for (int i = 0; i < count; i++)
        if (PtInRect(&buttons[i].r, pt)) {
            action(buttons[i].id);
            return;
        }
    if (page == MODEL) {
        down = 1;
        dx = x;
        base = angle;
        return;
    }
    if (page != TANK)
        return;
    int best = -1, z = -1;
    for (int i = 0; i < g.tank.count; i++) {
        FishInstance *f = g.tank.fish + i;
        int u = (f->x - g.tank.camera.x) / UNIT - x / 2,
            v = (f->y - g.tank.camera.y) / UNIT - y / 2;
        if (abs(u) <= f->margin_x && abs(v) <= f->margin_y && f->z > z) {
            best = i;
            z = f->z;
        }
    }
    if (best >= 0) {
        selected = best;
        show(PROFILE);
    } else
        menu = !menu;
}
static HFONT font(int h, int bold) {
    return CreateFontW(-h, 0, 0, 0, bold, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                       L"Microsoft YaHei UI");
}
static LRESULT CALLBACK events(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    int x = (GET_X_LPARAM(lp) - left) * 960 / width, y = (GET_Y_LPARAM(lp) - top) * 640 / height;
    switch (msg) {
    case WM_CREATE:
        normal = font(23, 500);
        title = font(33, 700);
        small = font(19, 400);
        last = GetTickCount64();
        show(TANK);
        frame(w);
        hide = now + 5000;
        SetTimer(w, 1, 50, NULL);
        return 0;
    case WM_TIMER:
        frame(w);
        return 0;
    case WM_SIZE:
        width = max(3, min((int)LOWORD(lp), (int)HIWORD(lp) * 3 / 2));
        height = width * 2 / 3;
        left = (LOWORD(lp) - width) / 2;
        top = (HIWORD(lp) - height) / 2;
        return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (x < 0 || x >= 960 || y < 0 || y >= 640)
            return 0;
        if (msg == WM_LBUTTONDBLCLK && page == TANK) {
            if (feed(&g, &food, g.tank.camera.x / UNIT + x / 2, g.tank.camera.y / UNIT + y / 2,
                     meal)) {
                if (meal && !g.stock[meal])
                    meal = 0;
                menu = false;
                save();
            } else
                notice("投喂间隔为 3 秒");
        } else
            click(x, y);
        if (down)
            SetCapture(w);
        frame(w);
        UpdateWindow(w);
        return 0;
    case WM_MOUSEMOVE:
        if (down)
            angle = ((base + (x - dx) * 375) % 360000 + 360000) % 360000;
        return 0;
    case WM_LBUTTONUP:
        if (down)
            ReleaseCapture();
        down = 0;
        return 0;
    case WM_CAPTURECHANGED:
        down = 0;
        return 0;
    case WM_CHAR:
        if (page == RENAME) {
            int n = (int)wcslen(editing);
            if (wp == 13)
                action(11);
            else if (wp == 8 && n)
                editing[n - 1] = 0;
            else if (wp >= 32 && wp <= 65535 && n < 16) {
                editing[n] = (WCHAR)wp;
                editing[n + 1] = 0;
            }
        }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            if (page == TANK)
                DestroyWindow(w);
            else
                action(1);
        }
        if (testing && wp == VK_F8) {
            offset += DAY;
            notice("测试时间推进一天");
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        screen = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, 960, 640);
        HGDIOBJ old = SelectObject(screen, bmp);
        draw();
        if (left || top) {
            SaveDC(dc);
            ExcludeClipRect(dc, left, top, left + width, top + height);
            FillRect(dc, &ps.rcPaint, GetStockObject(BLACK_BRUSH));
            RestoreDC(dc, -1);
        }
        StretchBlt(dc, left, top, width, height, screen, 0, 0, 960, 640, SRCCOPY);
        SelectObject(screen, old);
        DeleteObject(bmp);
        DeleteDC(screen);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_DESTROY:
        save();
        DeleteObject(normal);
        DeleteObject(title);
        DeleteObject(small);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
int WINAPI WinMain(HINSTANCE app, HINSTANCE prev, LPSTR args, int visible) {
    (void)prev;
    SetProcessDPIAware();
    testing = !strcmp(args, "--test");
    HANDLE lock =
        CreateMutexW(NULL, FALSE, testing ? L"Local\\CyberFishTest" : L"Local\\CyberFishPlay");
    if (!lock || GetLastError() == ERROR_ALREADY_EXISTS)
        return 1;
    WCHAR dir[MAX_PATH];
    DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
    if (!len || len >= MAX_PATH - 40)
        return 2;
    if (testing) {
        wcscat(dir, L"\\CyberFishTest");
        CreateDirectoryW(dir, NULL);
    }
    if (!paths(dir))
        return 3;
    srand((unsigned)time(NULL));
    if (!read_save(primary, &g) && !read_save(backup, &g)) {
        if (GetFileAttributesW(primary) != INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesW(backup) != INVALID_FILE_ATTRIBUTES) {
            MessageBoxW(NULL, L"存档和备份均无法读取。已保留原文件。", L"CyberFish", MB_ICONERROR);
            return 4;
        }
        game_new(&g, time(NULL));
    }
    if (testing)
        offset = max(0LL, g.stamp - time(NULL));
    WNDCLASSW wc = {.style = CS_DBLCLKS,
                    .lpfnWndProc = events,
                    .hInstance = app,
                    .lpszClassName = L"CyberFish",
                    .hCursor = LoadCursor(NULL, IDC_ARROW)};
    if (!RegisterClassW(&wc))
        return 5;
    RECT bounds = {0, 0, 960, 640};
    AdjustWindowRect(&bounds, WS_OVERLAPPEDWINDOW, FALSE);
    HWND w = CreateWindowW(
        wc.lpszClassName, testing ? L"CyberFish  /  测试模式  F8 +1天" : L"CyberFish  /  赛博鱼缸",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, bounds.right - bounds.left,
        bounds.bottom - bounds.top, NULL, NULL, app, NULL);
    if (!w)
        return 6;
    ShowWindow(w, visible);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CloseHandle(lock);
    return 0;
}