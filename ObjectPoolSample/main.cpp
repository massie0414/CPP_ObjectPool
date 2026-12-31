// オブジェクトプールのサンプル (Win32 + GDI+)
//
// 左側: 弾を撃つゲーム画面。弾の数字は、プールの何番目の枠を使っているかを表します。
// 右側: 弾128発分のプール。どの枠が使用中で、いつ回収されたかを表示します。
//
// オブジェクトプールの処理は BulletPool.h、弾を撃つ側の処理は Game.h にあります。

#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <dwmapi.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <string>

// NOMINMAXを定義するとGDI+のヘッダーがmin/maxを見つけられないため補う
namespace Gdiplus
{
    using std::max;
    using std::min;
}
#include <gdiplus.h>

#include "Game.h"

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")

using namespace Gdiplus;
using Game::Bullet;
using Game::BulletPool;
using Game::RecycleReason;
using Game::ShotType;

namespace
{
    // 画面はこの大きさを基準に設計し、ウィンドウサイズに合わせて拡大縮小する
    constexpr float kCanvasWidth = 1280.0f;
    constexpr float kCanvasHeight = 720.0f;

    // 左側のステージ
    constexpr float kFieldLeft = 40.0f;
    constexpr float kFieldTop = 104.0f;
    constexpr float kFieldFooter = 36.0f; // ステージの下の説明欄

    // 右側のパネル
    constexpr float kPanelLeft = 580.0f;
    constexpr float kPanelWidth = 660.0f;
    constexpr float kPoolHeight = 364.0f;
    constexpr float kStatsTop = kFieldTop + kPoolHeight + 12.0f;
    constexpr float kStatsHeight = Game::kStageHeight + kFieldFooter - kPoolHeight - 12.0f;

    // プールの枠
    constexpr std::size_t kColumns = 16;
    constexpr float kCellPitchX = 40.0f;
    constexpr float kCellPitchY = 38.0f;
    constexpr float kCellWidth = 36.0f;
    constexpr float kCellHeight = 34.0f;

    constexpr float kSlowRate = 0.25f;     // スロー再生の速さ
    constexpr float kRecycleFlash = 0.6f; // 回収した枠を光らせる秒数
    constexpr float kFailFlash = 0.4f;    // 満杯の表示を残す秒数

    const Color kBackgroundColor(255, 24, 27, 36);
    const Color kTextColor(255, 235, 238, 245);
    const Color kSubTextColor(255, 160, 168, 185);
    const Color kPanelColor(255, 36, 41, 54);
    const Color kNodeColor(255, 50, 57, 74);
    const Color kDimColor(255, 104, 113, 136);
    const Color kWhite(255, 255, 255, 255);

    const Color kBlue(255, 84, 190, 255);
    const Color kGreen(255, 120, 220, 130);
    const Color kYellow(255, 255, 214, 92);
    const Color kRed(255, 255, 122, 105);
    const Color kPurple(255, 214, 150, 255);

    // ------------------------------------------------------------
    // アプリの状態
    // ------------------------------------------------------------
    // プールの枠1つ分の、表示用の記録
    struct SlotView
    {
        unsigned useCount = 0; // この枠を使った回数
        float recycleTime = -100.0f;
        RecycleReason reason = RecycleReason::Hit;
    };

    bool g_paused = false;
    bool g_slow = false;
    float g_time = 0.0f;
    float g_failTime = -100.0f;
    ShotType g_shotType = ShotType::Single;
    Game::Input g_input;
    Game::World g_world;
    std::array<SlotView, BulletPool::kCapacity> g_slots;
    std::array<unsigned, 3> g_recycleCounts; // RecycleReasonの順

    const Color& GetReasonColor(RecycleReason reason)
    {
        switch (reason)
        {
        case RecycleReason::Hit:       return kRed;
        case RecycleReason::OutOfArea: return kGreen;
        default:                       return kPurple;
        }
    }

    const wchar_t* GetShotName(ShotType type)
    {
        switch (type)
        {
        case ShotType::Single:   return L"通常弾";
        case ShotType::ThreeWay: return L"3方向弾";
        default:                 return L"全方位弾";
        }
    }

    void Restart()
    {
        g_paused = false;
        g_time = 0.0f;
        g_failTime = -100.0f;
        g_slots = {};
        g_recycleCounts = {};
        g_world.Reset();
    }

    void SetUpCallbacks()
    {
        g_world.pool.onSpawn = [](std::size_t index)
        {
            ++g_slots[index].useCount;
        };
        g_world.pool.onRecycle = [](std::size_t index, RecycleReason reason)
        {
            g_slots[index].recycleTime = g_time;
            g_slots[index].reason = reason;
            ++g_recycleCounts[static_cast<std::size_t>(reason)];
        };
    }

    void Update(float deltaTime)
    {
        if (g_paused)
        {
            return;
        }

        deltaTime *= g_slow ? kSlowRate : 1.0f;
        g_time += deltaTime;

        const unsigned failCount = g_world.GetFailCount();
        g_world.Update(g_input, g_shotType, deltaTime);
        if (g_world.GetFailCount() != failCount)
        {
            g_failTime = g_time;
        }
    }

    void OnKeyDown(HWND hwnd, WPARAM key, bool isRepeat)
    {
        switch (key)
        {
        case VK_LEFT:  g_input.left = true; return;
        case VK_RIGHT: g_input.right = true; return;
        case VK_SPACE: g_input.fire = true; return;
        }
        if (isRepeat)
        {
            return;
        }
        switch (key)
        {
        case '1': g_shotType = ShotType::Single; break;
        case '2': g_shotType = ShotType::ThreeWay; break;
        case '3': g_shotType = ShotType::Ring; break;
        case 'S': g_slow = !g_slow; break;
        case 'P': g_paused = !g_paused; break;
        case 'R': Restart(); break;
        case VK_ESCAPE: DestroyWindow(hwnd); break;
        }
    }

    void OnKeyUp(WPARAM key)
    {
        switch (key)
        {
        case VK_LEFT:  g_input.left = false; break;
        case VK_RIGHT: g_input.right = false; break;
        case VK_SPACE: g_input.fire = false; break;
        }
    }

    // ------------------------------------------------------------
    // 描画の補助
    // ------------------------------------------------------------
    // tが0ならa、1ならb
    Color Mix(const Color& a, const Color& b, float t)
    {
        const auto mix = [t](BYTE from, BYTE to)
        {
            return static_cast<BYTE>(from + (to - from) * t);
        };
        return Color(255, mix(a.GetR(), b.GetR()), mix(a.GetG(), b.GetG()), mix(a.GetB(), b.GetB()));
    }

    void FillRect(Graphics& g, const Color& color, const RectF& rect)
    {
        const SolidBrush brush(color);
        g.FillRectangle(&brush, rect);
    }

    void FillCircle(Graphics& g, const Color& color, float x, float y, float radius)
    {
        const SolidBrush brush(color);
        g.FillEllipse(&brush, x - radius, y - radius, radius * 2.0f, radius * 2.0f);
    }

    // xは、alignmentに応じて文字列の左端、中央、右端になる
    void DrawTextAt(Graphics& g, const std::wstring& text, float x, float y, float size, const Color& color,
        StringAlignment alignment = StringAlignmentNear, INT style = FontStyleRegular)
    {
        const FontFamily family(L"Yu Gothic UI");
        const Font font(&family, size, style, UnitPixel);
        const SolidBrush brush(color);
        StringFormat format(StringFormat::GenericTypographic());
        format.SetAlignment(alignment);
        g.DrawString(text.c_str(), -1, &font, PointF(x, y), &format, &brush);
    }

    // ------------------------------------------------------------
    // ゲーム画面
    // ------------------------------------------------------------
    void DrawPlayer(Graphics& g, float x)
    {
        const std::array<PointF, 4> body = { {
            { x, Game::kPlayerY - 24.0f }, { x + 20.0f, Game::kPlayerY + 18.0f },
            { x, Game::kPlayerY + 8.0f }, { x - 20.0f, Game::kPlayerY + 18.0f },
        } };
        const SolidBrush brush(kBlue);
        g.FillPolygon(&brush, body.data(), static_cast<INT>(body.size()));
    }

    void DrawEnemy(Graphics& g, const Game::Enemy& enemy)
    {
        if (enemy.IsAlive())
        {
            FillCircle(g, kRed, enemy.x, enemy.y, Game::kEnemyRadius);
            FillCircle(g, kBackgroundColor, enemy.x - 7.0f, enemy.y + 2.0f, 4.0f);
            FillCircle(g, kBackgroundColor, enemy.x + 7.0f, enemy.y + 2.0f, 4.0f);
            return;
        }

        // 倒れた直後に広がる輪
        const float progress = (Game::kEnemyRespawnTime - enemy.respawnTime) / 0.4f;
        if (progress < 1.0f)
        {
            const float radius = Game::kEnemyRadius * (0.8f + progress);
            const Pen pen(Mix(kRed, kPanelColor, progress), 4.0f);
            g.DrawEllipse(&pen, enemy.x - radius, enemy.y - radius, radius * 2.0f, radius * 2.0f);
        }
    }

    void DrawField(Graphics& g)
    {
        const RectF field(0.0f, 0.0f, Game::kStageWidth, Game::kStageHeight);
        const GraphicsState saved = g.Save();
        g.TranslateTransform(kFieldLeft, kFieldTop);
        g.SetClip(field, CombineModeIntersect);
        FillRect(g, kPanelColor, field);

        for (const Game::Enemy& enemy : g_world.GetEnemies())
        {
            DrawEnemy(g, enemy);
        }

        // 使用中の弾だけを描く
        const auto& bullets = g_world.pool.GetBullets();
        for (std::size_t i = 0; i < bullets.size(); ++i)
        {
            const Bullet& bullet = bullets[i];
            if (!bullet.active)
            {
                continue;
            }
            FillCircle(g, kYellow, bullet.x, bullet.y, Game::kBulletRadius);
            DrawTextAt(g, std::to_wstring(i), bullet.x, bullet.y - 7.5f, 11.0f, kBackgroundColor,
                StringAlignmentCenter, FontStyleBold);
        }

        DrawPlayer(g, g_world.GetPlayerX());
        g.Restore(saved);

        const float footerTop = kFieldTop + Game::kStageHeight;
        FillRect(g, kNodeColor, RectF(kFieldLeft, footerTop, Game::kStageWidth, kFieldFooter));
        DrawTextAt(g, std::format(L"弾の種類: {}", GetShotName(g_shotType)), kFieldLeft + 14.0f, footerTop + 7.0f, 16.0f, kTextColor);
        DrawTextAt(g, L"弾の数字 = プールの枠の番号", kFieldLeft + Game::kStageWidth - 14.0f, footerTop + 8.0f, 14.0f,
            kSubTextColor, StringAlignmentFar);
    }

    // ------------------------------------------------------------
    // プールの表示
    // ------------------------------------------------------------
    void DrawLegend(Graphics& g, float y)
    {
        struct Item
        {
            const wchar_t* label;
            Color color;
            float x;
        };
        const std::array<Item, 4> items = { {
            { L"使用中", kYellow, 190.0f },
            { L"命中で回収", kRed, 266.0f },
            { L"画面外で回収", kGreen, 368.0f },
            { L"寿命切れで回収", kPurple, 484.0f },
        } };
        for (const Item& item : items)
        {
            FillRect(g, item.color, RectF(kPanelLeft + item.x, y + 4.0f, 12.0f, 12.0f));
            DrawTextAt(g, item.label, kPanelLeft + item.x + 18.0f, y, 14.0f, kSubTextColor);
        }
    }

    void DrawSlot(Graphics& g, std::size_t index, bool isNext)
    {
        const Bullet& bullet = g_world.pool.GetBullets()[index];
        const SlotView& slot = g_slots[index];
        const RectF rect(
            kPanelLeft + 12.0f + static_cast<float>(index % kColumns) * kCellPitchX,
            kFieldTop + 46.0f + static_cast<float>(index / kColumns) * kCellPitchY,
            kCellWidth, kCellHeight);

        const float flash = std::clamp(1.0f - (g_time - slot.recycleTime) / kRecycleFlash, 0.0f, 1.0f);
        const Color color = bullet.active ? kYellow : Mix(kNodeColor, GetReasonColor(slot.reason), flash);
        FillRect(g, color, rect);

        const bool isBright = bullet.active || flash > 0.5f;
        DrawTextAt(g, std::to_wstring(index), rect.X + kCellWidth * 0.5f, rect.Y + 1.0f, 14.0f,
            isBright ? kBackgroundColor : kSubTextColor, StringAlignmentCenter, FontStyleBold);
        if (slot.useCount > 0)
        {
            DrawTextAt(g, std::format(L"{}回", slot.useCount), rect.X + kCellWidth * 0.5f, rect.Y + 16.0f, 10.0f,
                isBright ? kBackgroundColor : kDimColor, StringAlignmentCenter);
        }

        if (bullet.active)
        {
            // 残りの寿命
            FillRect(g, kBackgroundColor, RectF(rect.X, rect.Y + kCellHeight - 4.0f, kCellWidth, 4.0f));
            FillRect(g, kBlue, RectF(rect.X, rect.Y + kCellHeight - 4.0f,
                kCellWidth * bullet.life / BulletPool::kLifeTime, 4.0f));
        }
        if (isNext)
        {
            const Pen pen(kWhite, 2.5f);
            g.DrawRectangle(&pen, rect);
        }
    }

    void DrawPool(Graphics& g)
    {
        FillRect(g, kPanelColor, RectF(kPanelLeft, kFieldTop, kPanelWidth, kPoolHeight));
        DrawTextAt(g, L"弾のプール", kPanelLeft + 14.0f, kFieldTop + 9.0f, 19.0f, kTextColor, StringAlignmentNear, FontStyleBold);
        DrawLegend(g, kFieldTop + 13.0f);

        const std::size_t next = g_world.pool.FindFree();
        for (std::size_t i = 0; i < BulletPool::kCapacity; ++i)
        {
            DrawSlot(g, i, i == next);
        }

        if (g_time - g_failTime < kFailFlash)
        {
            const Pen pen(kRed, 4.0f);
            g.DrawRectangle(&pen, RectF(kPanelLeft, kFieldTop, kPanelWidth, kPoolHeight));
        }
    }

    // ------------------------------------------------------------
    // 集計の表示
    // ------------------------------------------------------------
    void DrawRow(Graphics& g, const wchar_t* label, const std::wstring& value, float left, float right, float y, const Color& color)
    {
        DrawTextAt(g, label, left, y, 15.0f, kSubTextColor);
        DrawTextAt(g, value, right, y - 1.0f, 16.0f, color, StringAlignmentFar, FontStyleBold);
    }

    void DrawStats(Graphics& g)
    {
        FillRect(g, kPanelColor, RectF(kPanelLeft, kStatsTop, kPanelWidth, kStatsHeight));

        const std::size_t active = g_world.pool.CountActive();
        const bool isFull = active == BulletPool::kCapacity;
        const float left = kPanelLeft + 14.0f;
        const float barWidth = kPanelWidth - 28.0f;

        DrawTextAt(g, std::format(L"使用中 {} / {}", active, BulletPool::kCapacity), left, kStatsTop + 8.0f, 19.0f,
            isFull ? kRed : kYellow, StringAlignmentNear, FontStyleBold);
        DrawTextAt(g, isFull ? L"満杯：SpawnBullet は false を返す" : L"白い枠：次の発射で使う空き",
            left + barWidth, kStatsTop + 12.0f, 14.0f, isFull ? kRed : kSubTextColor, StringAlignmentFar);
        FillRect(g, kNodeColor, RectF(left, kStatsTop + 38.0f, barWidth, 10.0f));
        FillRect(g, isFull ? kRed : kYellow, RectF(left, kStatsTop + 38.0f,
            barWidth * static_cast<float>(active) / static_cast<float>(BulletPool::kCapacity), 10.0f));

        const float leftEnd = left + 290.0f;
        const float top = kStatsTop + 60.0f;
        const auto count = [](unsigned value) { return std::format(L"{} 発", value); };
        DrawRow(g, L"発射した弾", count(g_world.GetSpawnCount()), left, leftEnd, top, kTextColor);
        DrawRow(g, L"回収：命中", count(g_recycleCounts[0]), left, leftEnd, top + 22.0f, kRed);
        DrawRow(g, L"回収：画面外", count(g_recycleCounts[1]), left, leftEnd, top + 44.0f, kGreen);
        DrawRow(g, L"回収：寿命切れ", count(g_recycleCounts[2]), left, leftEnd, top + 66.0f, kPurple);
        DrawRow(g, L"満杯で撃てなかった弾", count(g_world.GetFailCount()), left, leftEnd, top + 88.0f, kTextColor);

        const float right = left + 326.0f;
        const float rightEnd = left + barWidth;
        DrawRow(g, L"弾1発の大きさ", std::format(L"{} バイト", sizeof(Bullet)), right, rightEnd, top, kTextColor);
        DrawRow(g, L"プール全体（固定）", std::format(L"{} バイト", sizeof(Bullet) * BulletPool::kCapacity), right, rightEnd, top + 22.0f, kTextColor);
        DrawTextAt(g, L"弾のために new を呼ぶ回数", right, top + 46.0f, 14.0f, kTextColor, StringAlignmentNear, FontStyleBold);
        DrawRow(g, L"オブジェクトプール", L"0 回", right, rightEnd, top + 66.0f, kGreen);
        DrawRow(g, L"発射のたびに new する場合", std::format(L"{} 回", g_world.GetSpawnCount()), right, rightEnd, top + 88.0f, kRed);
    }

    // ------------------------------------------------------------
    // 画面全体
    // ------------------------------------------------------------
    void DrawScene(Graphics& g)
    {
        DrawTextAt(g, L"オブジェクトプールのサンプル", 40.0f, 18.0f, 30.0f, kTextColor, StringAlignmentNear, FontStyleBold);
        DrawTextAt(g, L"使い終わった弾を回収し、同じ枠を次の発射で再利用します。", 40.0f, 62.0f, 17.0f, kSubTextColor);
        DrawTextAt(g, std::format(L"{}{}", g_paused ? L"[一時停止中]　" : L"", g_slow ? L"[スロー]" : L""),
            1240.0f, 62.0f, 17.0f, kYellow, StringAlignmentFar);

        DrawField(g);
        DrawPool(g);
        DrawStats(g);

        DrawTextAt(g, L"← →: 移動　　Space: 発射（押し続けると連射）　　1: 通常弾　　2: 3方向弾　　3: 全方位弾（満杯になる）",
            40.0f, 662.0f, 16.0f, kSubTextColor);
        DrawTextAt(g, L"S: スロー　　P: 一時停止 / 再開　　R: 最初から　　Esc: 終了", 40.0f, 686.0f, 16.0f, kSubTextColor);
    }

    void OnPaint(HWND hwnd)
    {
        PAINTSTRUCT ps;
        const HDC hdc = BeginPaint(hwnd, &ps);

        RECT rect;
        GetClientRect(hwnd, &rect);
        const int width = rect.right;
        const int height = rect.bottom;

        if (width > 0 && height > 0)
        {
            // ちらつき防止のため、裏画面に描いてからまとめて転送する
            const HDC backDc = CreateCompatibleDC(hdc);
            const HBITMAP backBitmap = CreateCompatibleBitmap(hdc, width, height);
            const HGDIOBJ oldBitmap = SelectObject(backDc, backBitmap);
            {
                Graphics g(backDc);
                g.SetSmoothingMode(SmoothingModeAntiAlias);
                g.SetTextRenderingHint(TextRenderingHintAntiAlias);
                g.Clear(kBackgroundColor);

                // 縦横比を保って中央に表示する
                const float scale = std::max(std::min(width / kCanvasWidth, height / kCanvasHeight), 0.001f);
                g.TranslateTransform((width - kCanvasWidth * scale) * 0.5f, (height - kCanvasHeight * scale) * 0.5f);
                g.ScaleTransform(scale, scale);
                DrawScene(g);
            }
            BitBlt(hdc, 0, 0, width, height, backDc, 0, 0, SRCCOPY);

            SelectObject(backDc, oldBitmap);
            DeleteObject(backBitmap);
            DeleteDC(backDc);
        }

        EndPaint(hwnd, &ps);
    }

    // ------------------------------------------------------------
    // ウィンドウ
    // ------------------------------------------------------------
    LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_KEYDOWN:
            OnKeyDown(hwnd, wParam, (HIWORD(lParam) & KF_REPEAT) != 0);
            return 0;
        case WM_KEYUP:
            OnKeyUp(wParam);
            return 0;
        case WM_KILLFOCUS:
            g_input = {}; // キーを離したことが通知されなくなるため
            return 0;
        case WM_PAINT:
            OnPaint(hwnd);
            return 0;
        case WM_ERASEBKGND:
            return 1; // 背景も裏画面で描くので消去しない
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    HWND CreateMainWindow(HINSTANCE instance)
    {
        WNDCLASSEXW wc = { sizeof(wc) };
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WindowProc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"ObjectPoolSampleWindow";
        if (!RegisterClassExW(&wc))
        {
            return nullptr;
        }

        // 描画領域が1280x720 (画面の拡大率を考慮) になるウィンドウサイズを求める
        const UINT dpi = GetDpiForSystem();
        RECT rect = { 0, 0,
            MulDiv(static_cast<int>(kCanvasWidth), dpi, 96),
            MulDiv(static_cast<int>(kCanvasHeight), dpi, 96) };
        AdjustWindowRectExForDpi(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);

        return CreateWindowExW(0, wc.lpszClassName, L"オブジェクトプールのサンプル", WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
            nullptr, nullptr, instance, nullptr);
    }

    int RunMainLoop(HWND hwnd)
    {
        using Clock = std::chrono::steady_clock;
        auto previousTime = Clock::now();

        while (true)
        {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                if (msg.message == WM_QUIT)
                {
                    return static_cast<int>(msg.wParam);
                }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }

            // 前のフレームからの経過秒数。ウィンドウ移動中などで
            // 長く止まったときに値が飛ばないよう、上限を設ける。
            const auto currentTime = Clock::now();
            const float deltaTime = std::chrono::duration<float>(currentTime - previousTime).count();
            previousTime = currentTime;
            Update(std::min(deltaTime, 0.05f));

            InvalidateRect(hwnd, nullptr, FALSE);
            UpdateWindow(hwnd);

            // 画面の更新タイミングまで待つ
            if (FAILED(DwmFlush()))
            {
                Sleep(16);
            }
        }
    }
}

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int showCommand)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    ULONG_PTR gdiplusToken = 0;
    const GdiplusStartupInput startupInput;
    if (GdiplusStartup(&gdiplusToken, &startupInput, nullptr) != Ok)
    {
        return 1;
    }

    SetUpCallbacks();
    Restart();

    int result = 1;
    if (const HWND hwnd = CreateMainWindow(instance))
    {
        ShowWindow(hwnd, showCommand);
        result = RunMainLoop(hwnd);
    }

    GdiplusShutdown(gdiplusToken);
    return result;
}

