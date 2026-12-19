// Loads the native FL plugin the way FL Studio does and checks it. Exit code = number of failed checks.
// Usage: afax_fl_host <AfAX_x64.dll> [screenshot.bmp]
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <mmsystem.h>
#include <mmreg.h>
#include "fp_plugclass.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace
{

int failures = 0;

void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what);
    std::fflush (stdout);
    if (! ok)
        ++failures;
}

struct Host final : TFruityPlugHost
{
    int changes = 0, lastChanged = -1, hints = 0, latency = 0, resizes = 0, menuParam = -1;
    std::string lastHint;
    std::vector<float>* sidechain = nullptr;

    intptr_t _stdcall Dispatcher (TPluginTag, intptr_t id, intptr_t index, intptr_t value) override
    {
        static char edit[] = "Edit events", line[] = "-", clip[] = "Create automation clip";
        static TParamMenuEntry entries[] { { edit, 0 }, { line, 0 }, { clip, 0 } };
        if (id == FHD_GetParamMenuEntry)
        {
            menuParam = (int) index;
            return value < 3 ? (intptr_t) &entries[value] : 0;
        }
        if (id == FHD_SetLatency) latency = (int) value;
        if (id == FHD_EditorResized) ++resizes;
        return 0;
    }
    void _stdcall OnParamChanged (TPluginTag, int index, int) override { ++changes; lastChanged = index; }
    void _stdcall OnHint (TPluginTag, char* text) override { ++hints; lastHint = text; }
    void _stdcall GetInBuffer (TPluginTag, intptr_t index, PIOBuffer b) override
    {
        const bool on = index == 1 && sidechain != nullptr;
        b->Buffer = on ? sidechain->data() : nullptr;
        b->Flags = on ? IO_Filled : 0;
    }

    void _stdcall ComputeLRVol_Old (float&, float&, int, float) override {}
    void _stdcall Voice_Release (intptr_t) override {}
    void _stdcall Voice_Kill (intptr_t, BOOL) override {}
    int _stdcall Voice_ProcessEvent (intptr_t, intptr_t, intptr_t, intptr_t) override { return 0; }
    void _stdcall LockMix() override {}
    void _stdcall UnlockMix() override {}
    void _stdcall MIDIOut_Delayed (TPluginTag, intptr_t) override {}
    void _stdcall MIDIOut (TPluginTag, intptr_t) override {}
    void _stdcall AddWave_32FM_32FS_Ramp (void*, void*, int, float, float, float&, float&) override {}
    void _stdcall AddWave_32FS_32FS_Ramp (void*, void*, int, float, float, float&, float&) override {}
    bool _stdcall LoadSample (TSampleHandle&, char*, PWaveFormatExtensible, int) override { return false; }
    void* _stdcall GetSampleData (TSampleHandle, int&) override { return nullptr; }
    void _stdcall CloseSample (TSampleHandle) override {}
    int _stdcall GetSongMixingTime() override { return 0; }
    double _stdcall GetSongMixingTime_A() override { return 0; }
    double _stdcall GetSongPlayingTime() override { return 0; }
    void _stdcall OnControllerChanged (TPluginTag, intptr_t, intptr_t) override {}
    void* _stdcall GetSendBuffer (intptr_t) override { return nullptr; }
    void _stdcall PlugMsg_Delayed (TPluginTag, intptr_t) override {}
    void _stdcall PlugMsg_Kill (TPluginTag, intptr_t) override {}
    void _stdcall GetSampleInfo (TSampleHandle, PSampleInfo) override {}
    void _stdcall DistWave_32FM (int, int, void*, int, float, float, float) override {}
    void* _stdcall GetMixBuffer (int) override { return nullptr; }
    void* _stdcall GetInsBuffer (TPluginTag, int) override { return nullptr; }
    bool _stdcall PromptEdit (int, int, char*, char*, int&) override { return false; }
    void _stdcall SuspendOutput() override {}
    void _stdcall ResumeOutput() override {}
    void _stdcall GetSampleRegion (TSampleHandle, int, PSampleRegion) override {}
    void _stdcall ComputeLRVol (float&, float&, float, float) override {}
    void _stdcall LockPlugin (TPluginTag) override {}
    void _stdcall UnlockPlugin (TPluginTag) override {}
    void _stdcall LockMix_Shared_Old() override {}
    void _stdcall UnlockMix_Shared_Old() override {}
    void _stdcall GetOutBuffer (TPluginTag, intptr_t, PIOBuffer) override {}
    TOutVoiceHandle _stdcall TriggerOutputVoice (TVoiceParams*, intptr_t, intptr_t) override { return -1; }
    void _stdcall OutputVoice_Release (TOutVoiceHandle) override {}
    void _stdcall OutputVoice_Kill (TOutVoiceHandle) override {}
    int _stdcall OutputVoice_ProcessEvent (TOutVoiceHandle, intptr_t, intptr_t, intptr_t) override { return 0; }
};

bool pumpUntil (const std::function<bool()>& done, int timeoutMs = 3000)
{
    const DWORD start = GetTickCount();
    for (;;)
    {
        MSG m;
        while (PeekMessageW (&m, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage (&m);
            DispatchMessageW (&m);
        }
        if (done())
            return true;
        if (GetTickCount() - start > (DWORD) timeoutMs)
            return false;
        MsgWaitForMultipleObjects (0, nullptr, FALSE, 10, QS_ALLINPUT);
    }
}

void pump (int ms) { pumpUntil ([] { return false; }, ms); }

struct Plug
{
    TFruityPlug* p;

    std::string name (int section, int index, int value = 0) const
    {
        char text[256] {};
        p->GetName (section, index, value, text);
        return text;
    }
    int find (const char* n) const
    {
        for (int i = 0; i < p->Info->NumParams; ++i)
            if (name (FPN_Param, i) == n)
                return i;
        std::printf ("      no parameter called '%s'\n", n);
        return -1;
    }
    int get (int i) const { return p->ProcessParam (i, 0, REC_GetValue); }
    void set (int i, double v) const { p->ProcessParam (i, (int) std::lround (v * 65536.0), REC_UpdateValue); }
    std::vector<int> all() const
    {
        std::vector<int> v;
        for (int i = 0; i < p->Info->NumParams; ++i)
            v.push_back (get (i));
        return v;
    }
};

/** Renders a 440 Hz sine (L) and 660 Hz sine (R), returns the output; the last half is settled. */
std::vector<float> render (const Plug& plug, int blocks, int n = 512)
{
    static long long t = 0;
    std::vector<float> out;
    std::vector<float> in ((size_t) n * 2), dest ((size_t) n * 2);
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < n; ++i, ++t)
        {
            in[(size_t) i * 2] = 0.5f * (float) std::sin (2.0 * 3.14159265358979 * 440.0 * (double) t / 48000.0);
            in[(size_t) i * 2 + 1] = 0.25f * (float) std::sin (2.0 * 3.14159265358979 * 660.0 * (double) t / 48000.0);
        }
        plug.p->Eff_Render ((PWAV32FS) in.data(), (PWAV32FS) dest.data(), n);
        out.insert (out.end(), dest.begin(), dest.end());
    }
    return out;
}

double rms (const std::vector<float>& x, int ch)
{
    double e = 0;
    size_t n = 0;
    for (size_t i = x.size() / 4 * 2 + (size_t) ch; i < x.size(); i += 2, ++n)
        e += (double) x[i] * x[i];
    return std::sqrt (e / (double) std::max<size_t> (1, n));
}

bool finite (const std::vector<float>& x)
{
    return std::all_of (x.begin(), x.end(), [] (float v) { return std::isfinite (v); });
}

void mouse (HWND w, UINT down, UINT up, int x, int y)
{
    const LPARAM at = MAKELPARAM (x, y);
    SendMessageW (w, WM_MOUSEMOVE, 0, at);
    SendMessageW (w, down, down == WM_LBUTTONDOWN ? MK_LBUTTON : MK_RBUTTON, at);
    SendMessageW (w, up, 0, at);
}

/** Clicks until `arrived`. The real mouse pointer shares the desktop with these messages and
    can swallow one, so a click that had no effect at all is sent again (and reported). */
bool clickUntil (HWND w, UINT down, UINT up, int x, int y, const std::function<bool()>& arrived)
{
    for (int attempt = 1; attempt <= 4; ++attempt)
    {
        mouse (w, down, up, x, y);
        if (pumpUntil (arrived, 1000))
            return true;
        std::printf ("      click %d had no effect\n", attempt);
    }
    return false;
}

constexpr COLORREF backdrop = RGB (255, 0, 255); // the test window's own colour: the plugin must cover it

/** True when every sampled point of w on screen belongs to our own test window, so a
    capture can never contain anything else that is on the user's desktop. */
bool ownsItsScreenArea (HWND w)
{
    RECT r;
    GetWindowRect (w, &r);
    const HWND root = GetAncestor (w, GA_ROOT);
    for (int y = 0; y <= 20; ++y)
        for (int x = 0; x <= 20; ++x)
        {
            const POINT p { r.left + (r.right - r.left - 1) * x / 20, r.top + (r.bottom - r.top - 1) * y / 20 };
            if (GetAncestor (WindowFromPoint (p), GA_ROOT) != root)
                return false;
        }
    return true;
}

struct Picture
{
    int width = 0, height = 0;
    std::vector<std::uint32_t> pixels;
    double covered = 0.0; // share of pixels that are not the backdrop
    size_t colours = 0;
};

/** What the plugin window shows on screen (PrintWindow returns black for Direct2D child windows). */
Picture capture (HWND w)
{
    Picture pic;
    if (! ownsItsScreenArea (w))
        return pic;
    RECT r;
    GetClientRect (w, &r);
    POINT origin { 0, 0 };
    ClientToScreen (w, &origin);
    HDC screen = GetDC (nullptr), mem = CreateCompatibleDC (screen);
    BITMAPINFO bi {};
    bi.bmiHeader = { sizeof (bi.bmiHeader), r.right, -r.bottom, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection (screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject (mem, bmp);
    BitBlt (mem, 0, 0, r.right, r.bottom, screen, origin.x, origin.y, SRCCOPY);
    GdiFlush();
    pic.width = r.right;
    pic.height = r.bottom;
    pic.pixels.assign ((std::uint32_t*) bits, (std::uint32_t*) bits + (size_t) r.right * (size_t) r.bottom);
    SelectObject (mem, old);
    DeleteObject (bmp);
    DeleteDC (mem);
    ReleaseDC (nullptr, screen);

    std::set<std::uint32_t> seen;
    size_t ours = 0;
    for (auto& p : pic.pixels)
    {
        p &= 0xffffff;
        ours += p != 0xff00ff;
        seen.insert (p);
    }
    pic.covered = (double) ours / (double) pic.pixels.size();
    pic.colours = seen.size();
    return pic;
}

void save (const Picture& pic, const char* path)
{
    BITMAPINFOHEADER info { sizeof (info), pic.width, -pic.height, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    const DWORD size = (DWORD) (pic.pixels.size() * 4);
    BITMAPFILEHEADER h { 0x4D42, 54 + size, 0, 0, 54 };
    if (FILE* f = nullptr; size > 0 && fopen_s (&f, path, "wb") == 0)
    {
        fwrite (&h, sizeof (h), 1, f);
        fwrite (&info, sizeof (info), 1, f);
        fwrite (pic.pixels.data(), size, 1, f);
        fclose (f);
    }
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
        return 2;
    SetProcessDpiAwarenessContext (DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    HMODULE dll = LoadLibraryA (argv[1]);
    if (dll == nullptr)
    {
        std::printf ("FAIL  could not load %s (error %lu)\n", argv[1], GetLastError());
        return 2;
    }
    using Create = TFruityPlug* (_stdcall*) (TFruityPlugHost*, TPluginTag);
    const auto create = (Create) GetProcAddress (dll, "CreatePlugInstance");
    check (create != nullptr, "the DLL exports CreatePlugInstance");
    if (create == nullptr)
        return 2;

    Host host {};
    host.HostVersion = 26002002;
    Plug a { create (&host, 42) };
    check (a.p != nullptr && a.p->HostTag == 42 && std::string (a.p->Info->LongName) == "AfAX", "an instance is created");
    check ((a.p->Info->Flags & FPF_Generator) == 0 && (a.p->Info->Flags & FPF_NewVoiceParams) != 0, "it presents itself as an effect");

    a.p->Dispatcher (FPD_SetSampleRate, 0, 48000);
    a.p->Dispatcher (FPD_SetBlockSize, 0, 512);

    const int effect = a.find ("Effect"), outGain = a.find ("Output Gain"), bypass = a.find ("Bypass");
    {
        bool named = true, ascii = true;
        for (int i = 0; i < a.p->Info->NumParams; ++i)
        {
            const auto n = a.name (FPN_Param, i);
            named &= ! n.empty() && ! a.name (FPN_ParamValue, i, a.get (i)).empty();
            for (char c : n)
                ascii &= (unsigned char) c < 128;
        }
        std::printf ("      %d parameters; effect 0 is '%s'\n", a.p->Info->NumParams, a.name (FPN_ParamValue, effect, 0).c_str());
        check (effect == 0 && named && ascii, "every parameter has a name and a value text FL can show");
        check ((a.p->Dispatcher (FPD_GetParamInfo, effect, 0) & PI_CantInterpolate) != 0
                   && (a.p->Dispatcher (FPD_GetParamInfo, outGain, 0) & PI_Centered) != 0, "choices and centred gains are marked for FL's event editor");
    }

    {
        const auto x = render (a, 60);
        check (std::abs (rms (x, 0) - 0.5 / std::sqrt (2.0)) < 0.005 && std::abs (rms (x, 1) - 0.25 / std::sqrt (2.0)) < 0.005,
               "the default flat EQ passes left and right through unchanged");
        const int before = host.changes;
        a.set (outGain, 0.5 - 6.0206 / 48.0);
        const auto y = render (a, 60);
        check (std::abs (rms (y, 0) / rms (x, 0) - 0.5) < 0.01 && host.changes == before, "automating Output Gain by -6 dB halves the level, with no echo to FL");
        check (finite (render (a, 4, 4096)), "blocks larger than announced are handled");
        a.set (outGain, 0.5);
    }

    bool sound = true;
    for (int e = 0; e < 13; ++e)
    {
        a.set (effect, e / 12.0);
        // The plugin prepares the new effect on the message thread, so keep it running.
        for (int i = 0; i < 10; ++i)
        {
            pump (20);
            const auto x = render (a, 8);
            sound &= finite (x) && (i < 9 || rms (x, 0) > 0.001);
        }
    }
    check (sound, "all 13 effects play while FL switches between them");

    {
        // PaineKompura with lookahead reports latency; external sidechain ducks.
        a.set (effect, 3 / 12.0);
        a.set (a.find ("PaineKompura Lookahead"), 1.0);
        check (pumpUntil ([&] { render (a, 4); return host.latency == 480; }), "10 ms of lookahead is reported to FL as 480 samples");
        a.set (a.find ("PaineKompura Lookahead"), 0.0);
        check (pumpUntil ([&] { render (a, 4); return host.latency == 0; }), "and back to none");

        a.set (a.find ("PaineKompura Auto Gain"), 0.0);
        a.set (a.find ("PaineKompura Threshold"), 0.5);
        a.set (a.find ("PaineKompura Sidechain"), 1.0);
        const double open = rms (render (a, 200), 0);
        std::vector<float> key (1024);
        for (size_t i = 0; i < key.size(); ++i)
            key[i] = (i / 2) % 48 < 24 ? 0.9f : -0.9f;
        host.sidechain = &key;
        const double ducked = rms (render (a, 200), 0);
        host.sidechain = nullptr;
        std::printf ("      level %.3f without a key signal, %.3f with one\n", open, ducked);
        check (ducked < 0.5 * open, "a track sidechained in FL's mixer ducks the compressor");
    }

    {
        IStream* s = nullptr;
        CreateStreamOnHGlobal (nullptr, TRUE, &s);
        a.p->SaveRestoreState (s, TRUE);
        Plug b { create (&host, 43) };
        const bool differs = a.all() != b.all();
        s->Seek ({}, STREAM_SEEK_SET, nullptr);
        const int before = host.changes;
        b.p->SaveRestoreState (s, FALSE);
        pump (100);
        check (differs && a.all() == b.all() && host.changes == before, "a saved project restores every setting");

        IStream* junk = nullptr;
        CreateStreamOnHGlobal (nullptr, TRUE, &junk);
        const int bad[] { 1 << 30, 5, 7 };
        junk->Write (bad, sizeof (bad), nullptr);
        junk->Seek ({}, STREAM_SEEK_SET, nullptr);
        b.p->SaveRestoreState (junk, FALSE);
        check (a.all() == b.all(), "a damaged state is ignored");
        junk->Release();
        s->Release();
        b.p->DestroyObject();
    }

    {
        WNDCLASSW wc {};
        wc.lpfnWndProc = DefWindowProcW;
        wc.lpszClassName = L"AfaxFlHost";
        wc.hbrBackground = CreateSolidBrush (backdrop);
        RegisterClassW (&wc);
        HWND parent = CreateWindowExW (WS_EX_TOPMOST, L"AfaxFlHost", L"AfAX FL test", WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN, 40, 40, 1000, 700, nullptr, nullptr, nullptr, nullptr);

        a.p->Dispatcher (FPD_ShowEditor, 0, (intptr_t) parent);
        HWND w = a.p->EditorHandle;
        check (w != nullptr && IsWindow (w) && GetParent (w) == parent, "the window opens inside FL's");
        RECT r {};
        GetClientRect (w, &r);
        const double scale = r.right / 900.0;
        std::printf ("      window %ld x %ld\n", r.right, r.bottom);
        check (r.right >= 600 && std::abs (r.right * 2.0 / 3.0 - r.bottom) < 3, "at its normal shape");
        pump (300);

        auto at = [scale] (int v) { return (int) std::lround (v * scale); };
        // Bypass is the button at the right end of the header.
        const int was = a.get (bypass), before = host.changes;
        check (clickUntil (w, WM_LBUTTONDOWN, WM_LBUTTONUP, at (836), at (26), [&] { return a.get (bypass) != was; }) && host.changes > before && host.lastChanged == bypass && host.lastHint.find ("Bypass") == 0,
               "clicking Bypass tells FL, so it can be recorded as automation");
        check (clickUntil (w, WM_LBUTTONDOWN, WM_LBUTTONUP, at (836), at (26), [&] { return a.get (bypass) == was; }), "and clicking again brings the effect back");

        check (clickUntil (w, WM_RBUTTONDOWN, WM_RBUTTONUP, at (836), at (26), [&] { return host.menuParam == bypass; }) && a.get (bypass) == was, "right-clicking a button opens FL's menu for it without switching it");
        pump (50);

        SetWindowPos (parent, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        Picture pic;
        const bool drawn = pumpUntil ([&] { render (a, 2); pic = capture (w); return pic.covered > 0.99 && pic.colours > 200; }, 5000);
        std::printf ("      on screen: visible %d, unobstructed %d, %.1f %% drawn, %zu colours\n",
                     IsWindowVisible (w), ownsItsScreenArea (w), pic.covered * 100.0, pic.colours);
        if (pic.pixels.empty())
            std::printf ("SKIP  the window could not be seen on this desktop, so its drawing was not checked\n");
        else
            check (drawn, "the plugin draws its whole window");
        if (argc > 2)
            save (pic, argv[2]);

        a.p->Dispatcher (FPD_ShowEditor, 0, 0);
        check (! IsWindow (w) && a.p->EditorHandle == nullptr, "the window closes");
        bool again = true;
        for (int i = 0; i < 3; ++i)
        {
            a.p->Dispatcher (FPD_ShowEditor, 0, (intptr_t) parent);
            again &= IsWindow (a.p->EditorHandle) != 0;
            pump (50);
            a.p->Dispatcher (FPD_ShowEditor, 0, 0);
        }
        check (again, "and can be reopened");
        check (finite (render (a, 20)), "with the sound still running");
        a.p->Dispatcher (FPD_ShowEditor, 0, (intptr_t) parent); // removed from the mixer with its window open
        DestroyWindow (parent);
    }

    a.p->DestroyObject();
    Plug c { create (&host, 44) };
    check (c.p != nullptr && finite (render (c, 20)), "a new instance works after the last one was removed");
    c.p->DestroyObject();
    check (FreeLibrary (dll) != 0, "the DLL unloads");

    std::printf ("%d failed\n", failures);
    return failures;
}
