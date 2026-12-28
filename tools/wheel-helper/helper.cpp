// For a Ride wheel helper (Windows). A web page can only reach wheels that follow the open USB standard. This little program passes the game's forces to the
// wheel through its own Windows driver (DirectInput), the way other PC games do, so any wheel that works in those works here.
// It listens on this computer only, talks only to the game's own page, and lets go of the wheel when the game stops talking for a fifth of a second.
// A page that says 'hello 2' is also told where the rim stands, the moment it moves ('a' and a number from -32767 to 32767), and now and then how long the wheel's driver takes for one force ('t', in
// thousandths of a millisecond). The page steadies the rim with that, far sooner than a browser could notice the wheel move.
// Build: npm run helper
#define DIRECTINPUT_VERSION 0x0800
#define INITGUID
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <dinput.h>
#include <wincrypt.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
using std::string;

static const int PORT = 47615;
static HWND window; static IDirectInput8W *input; static IDirectInputDevice8W *wheel; static IDirectInputEffect *effect; static string wheelName, trouble;
static HANDLE moved; static DWORD axis; static bool restart, polled; static double took, longest; static int forces;
static double clockMs() { static LARGE_INTEGER f; LARGE_INTEGER n; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&n); return n.QuadPart * 1000.0 / f.QuadPart; }

static string utf8(const wchar_t *w) { char b[600]; int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, b, sizeof b, 0, 0); return n > 0 ? string(b) : string(); }

struct Found { GUID id; string name; bool driving; };
static BOOL CALLBACK onDevice(const DIDEVICEINSTANCEW *d, void *out) {
  BYTE kind = GET_DIDEVICE_TYPE(d->dwDevType); Found f = { d->guidInstance, utf8(d->tszProductName), kind == DI8DEVTYPE_DRIVING };
  auto &list = *(std::vector<Found> *)out; list.insert(f.driving ? list.begin() : list.end(), f); return DIENUM_CONTINUE;
}
static BOOL CALLBACK onAxis(const DIDEVICEOBJECTINSTANCEW *o, void *out) { if (o->dwFlags & DIDOI_FFACTUATOR) { *(DWORD *)out = o->dwOfs; return DIENUM_STOP; } return DIENUM_CONTINUE; }

static void letGo() {
  if (effect) { effect->Stop(); effect->Release(); effect = 0; }
  if (wheel) { wheel->Unacquire(); wheel->Release(); wheel = 0; } wheelName.clear();
}
static HRESULT setForce(LONG force) {
  DICONSTANTFORCE c = { force }; DIEFFECT e = {}; e.dwSize = sizeof e; e.cbTypeSpecificParams = sizeof c; e.lpvTypeSpecificParams = &c;
  // Only the force itself is new, so the effect should go on playing. A driver that cannot do that says so, and is then left to start it again its own way.
  double from = clockMs(); HRESULT r = effect->SetParameters(&e, DIEP_TYPESPECIFICPARAMS | (restart ? 0 : DIEP_NORESTART)); if (FAILED(r) && !restart && (r == DIERR_EFFECTPLAYING || r == DIERR_INVALIDPARAM || r == DIERR_UNSUPPORTED)) { restart = true; r = effect->SetParameters(&e, DIEP_TYPESPECIFICPARAMS); }
  double ms = clockMs() - from; took += (ms - took) * .02; if (ms > longest) longest = ms; forces++; return r;
}
static bool take(const Found &f) {
  if (FAILED(input->CreateDevice(f.id, &wheel, 0))) return false;
  axis = DIJOFS_X; restart = false; LONG along = 1; DICONSTANTFORCE c = { 0 }; HRESULT r;
  if (SUCCEEDED(r = wheel->SetDataFormat(&c_dfDIJoystick2)) && SUCCEEDED(r = wheel->SetCooperativeLevel(window, DISCL_EXCLUSIVE | DISCL_BACKGROUND))) {
    DIPROPDWORD p = { { sizeof(DIPROPDWORD), sizeof(DIPROPHEADER), 0, DIPH_DEVICE }, DIPROPAUTOCENTER_OFF }; wheel->SetProperty(DIPROP_AUTOCENTER, &p.diph);
    wheel->EnumObjects(onAxis, &axis, DIDFT_AXIS); p.dwData = DI_FFNOMINALMAX; wheel->SetProperty(DIPROP_FFGAIN, &p.diph); // another game may have left it turned down
    DIPROPRANGE span = { { sizeof(DIPROPRANGE), sizeof(DIPROPHEADER), axis, DIPH_BYOFFSET }, -32767, 32767 }; wheel->SetProperty(DIPROP_RANGE, &span.diph);
    DIPROPDWORD all = { { sizeof(DIPROPDWORD), sizeof(DIPROPHEADER), axis, DIPH_BYOFFSET }, 0 }; wheel->SetProperty(DIPROP_DEADZONE, &all.diph); all.dwData = 10000; wheel->SetProperty(DIPROP_SATURATION, &all.diph);
    HRESULT told = wheel->SetEventNotification(moved); polled = FAILED(told) || told == DI_POLLEDDEVICE;
    if (SUCCEEDED(r = wheel->Acquire())) {
      wheel->SendForceFeedbackCommand(DISFFC_RESET); wheel->SendForceFeedbackCommand(DISFFC_SETACTUATORSON); // nothing left over from the last program
      DIEFFECT e = {}; e.dwSize = sizeof e; e.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS; e.dwDuration = INFINITE; e.dwGain = DI_FFNOMINALMAX; e.dwTriggerButton = DIEB_NOTRIGGER;
      e.cAxes = 1; e.rgdwAxes = &axis; e.rglDirection = &along; e.cbTypeSpecificParams = sizeof c; e.lpvTypeSpecificParams = &c;
      if (SUCCEEDED(r = wheel->CreateEffect(GUID_ConstantForce, &e, &effect, 0)) && SUCCEEDED(r = effect->Start(1, 0))) { wheelName = f.name; return true; }
    }
  }
  char b[400]; snprintf(b, sizeof b, "%s refused (Windows code %08lx)", f.name.c_str(), (unsigned long)r); trouble = b; letGo(); return false;
}
static bool find() {
  letGo(); trouble = "Windows lists no wheel with force feedback. Check that it is on, plugged in, and set up in its own software."; std::vector<Found> list;
  input->EnumDevices(DI8DEVCLASS_GAMECTRL, onDevice, &list, DIEDFL_ATTACHEDONLY | DIEDFL_FORCEFEEDBACK); for (auto &f : list) if (take(f)) return true; return false;
}
// False once the wheel is gone for good.
static bool push(LONG force) {
  if (!effect) return false; HRESULT r = setForce(force); if (SUCCEEDED(r)) return true;
  if (r == DIERR_INPUTLOST || r == DIERR_NOTACQUIRED || r == DIERR_NOTEXCLUSIVEACQUIRED || r == DIERR_NOTDOWNLOADED) { if (SUCCEEDED(wheel->Acquire()) && SUCCEEDED(setForce(force)) && SUCCEEDED(effect->Start(1, 0))) return true; }
  return false;
}
// Where the rim stands. False if it cannot be read just now.
static bool stands(LONG &at) { if (!wheel) return false; wheel->Poll(); DIJOYSTATE2 j; if (FAILED(wheel->GetDeviceState(sizeof j, &j)) || axis > sizeof j - sizeof(LONG)) return false; at = *(LONG *)((BYTE *)&j + axis); return true; }

// The page speaks WebSocket.
static string header(const string &ask, const char *name) {
  string low = ask, key = string("\r\n") + name + ":"; for (auto &c : low) c = tolower((unsigned char)c); for (auto &c : key) c = tolower((unsigned char)c);
  size_t a = low.find(key); if (a == string::npos) return ""; a += key.size(); size_t b = ask.find("\r\n", a); string v = ask.substr(a, b - a); size_t s = v.find_first_not_of(' '); return s == string::npos ? "" : v.substr(s, v.find_last_not_of(' ') - s + 1);
}
static bool welcome(const string &o) { return o == "https://driving-game.aboudr800.workers.dev" || o == "http://localhost:5173" || o == "http://localhost:4173"; }
static string accept(const string &key) {
  string s = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"; HCRYPTPROV p = 0; HCRYPTHASH h = 0; BYTE d[20]; DWORD n = 20; char out[64]; DWORD m = sizeof out; bool ok = false;
  if (CryptAcquireContextW(&p, 0, 0, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) { if (CryptCreateHash(p, CALG_SHA1, 0, 0, &h)) { ok = CryptHashData(h, (const BYTE *)s.data(), s.size(), 0) && CryptGetHashParam(h, HP_HASHVAL, d, &n, 0) && CryptBinaryToStringA(d, 20, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, out, &m); CryptDestroyHash(h); } CryptReleaseContext(p, 0); }
  return ok ? string(out, m) : "";
}
static bool say(SOCKET s, const string &text) { string m; m += (char)0x81; size_t n = text.size() > 1000 ? 1000 : text.size(); if (n < 126) m += (char)n; else { m += (char)126; m += (char)(n >> 8); m += (char)(n & 255); } m.append(text, 0, n); return send(s, m.data(), (int)m.size(), 0) == (int)m.size(); }
static void pump() { MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }
// 1: something to read, 0: nothing in that time, -1: broken.
static int wait(SOCKET s, int ms) { fd_set f; FD_ZERO(&f); FD_SET(s, &f); timeval t = { ms / 1000, (ms % 1000) * 1000 }; int n = select(0, &f, 0, 0, &t); return n < 0 ? -1 : n > 0; }

static bool greet(SOCKET s) {
  string ask; char b[2048]; ULONGLONG end = GetTickCount64() + 2000; while (ask.find("\r\n\r\n") == string::npos) { if (GetTickCount64() > end || ask.size() > 16000) return false; int w = wait(s, 100); if (w < 0) return false; if (!w) continue; int n = recv(s, b, sizeof b, 0); if (n <= 0) return false; ask.append(b, n); }
  string key = header(ask, "Sec-WebSocket-Key"), from = header(ask, "Origin"); if (key.empty() || !welcome(from)) { const char *no = "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"; send(s, no, (int)strlen(no), 0); return false; }
  string yes = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + accept(key) + "\r\n\r\n"; return send(s, yes.data(), (int)yes.size(), 0) == (int)yes.size();
}
static void serve(SOCKET s) {
  if (!greet(s)) return; bool ok = find(); printf(ok ? "Connected to the game. Wheel: %s\n" : "The game is here, but: %s\n", ok ? wheelName.c_str() : trouble.c_str()); fflush(stdout); say(s, ok ? "wheel " + wheelName : "none " + trouble); if (!ok) return;
  // It sleeps until the page has something to say or the rim moves, whichever comes first.
  string got; char b[4096]; double heard = clockMs(), said = 0, lost = 0; bool pushing = false, tell = false; LONG was = 99999; WSAEVENT talk = WSACreateEvent(); WSAEventSelect(s, talk, FD_READ | FD_CLOSE); HANDLE both[2] = { talk, moved }; took = longest = 0; forces = 0;
  for (bool open = true; open;) {
    DWORD w = MsgWaitForMultipleObjects(tell ? 2 : 1, both, FALSE, lost ? 50 : tell && polled ? 2 : 20, QS_ALLINPUT); pump(); double now = clockMs(); if (w == WAIT_FAILED) break;
    if (pushing && now - heard > 200) { push(0); pushing = false; }
    if (tell) {
      LONG at; if (stands(at) && at != was) { was = at; if (!say(s, "a " + std::to_string(at))) break; }
      if (forces && now - said > 2000) { said = now; if (!say(s, "t " + std::to_string((int)(took * 1000)))) break; }
    }
    WSANETWORKEVENTS e; WSAEnumNetworkEvents(s, talk, &e); bool have = false; LONG force = 0;
    for (;;) { int n = recv(s, b, sizeof b, 0); if (n > 0) { got.append(b, n); heard = now; if (n == (int)sizeof b) continue; } else if (!n || WSAGetLastError() != WSAEWOULDBLOCK) open = false; break; }
    while (got.size() >= 6) { // the newest force is the only one that counts
      unsigned char a = got[0], c = got[1]; size_t len = c & 127; if (!(c & 128) || len > 125) { open = false; break; } if (got.size() < 6 + len) break;
      string text; for (size_t i = 0; i < len; i++) text += (char)(got[6 + i] ^ got[2 + (i & 3)]); got.erase(0, 6 + len); int kind = a & 15; if (kind == 8) { open = false; break; } if (kind != 1) continue;
      if (text == "hello 2") { tell = true; was = 99999; } else if (text.size() > 2 && text[0] == 'f' && text[1] == ' ') { force = strtol(text.c_str() + 2, 0, 10); if (force > 10000) force = 10000; if (force < -10000) force = -10000; have = true; }
    }
    // Another program may take the wheel for a moment, or its driver may stumble: that is tried again for a while before the page is told.
    if (open && have) { pushing = force != 0; if (push(force)) { if (lost) printf("The wheel is back.\n"); lost = 0; } else if (!lost) { lost = now; printf("The wheel stopped answering. Trying again.\n"); fflush(stdout); } else if (now - lost > 2000) { say(s, "none The wheel stopped answering."); break; } }
  }
  WSAEventSelect(s, 0, 0); WSACloseEvent(talk); u_long wait_ = 0; ioctlsocket(s, FIONBIO, &wait_); if (forces > 100) printf("%d forces sent. Your wheel's driver took %.2f ms for each, %.1f ms at most.\n", forces, took, longest);
  if (effect) push(0); letGo(); printf("The game let go of the wheel. Waiting.\n"); fflush(stdout);
}

static BOOL WINAPI closing(DWORD) { if (effect) { effect->Stop(); } return FALSE; }
int main() {
  SetConsoleOutputCP(CP_UTF8); SetConsoleTitleW(L"For a Ride wheel helper"); SetConsoleCtrlHandler(closing, TRUE); moved = CreateEventW(0, FALSE, FALSE, 0); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST); HINSTANCE me = GetModuleHandleW(0);
  WNDCLASSW k = {}; k.lpfnWndProc = DefWindowProcW; k.hInstance = me; k.lpszClassName = L"ForARideWheel"; RegisterClassW(&k); window = CreateWindowW(k.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 10, 10, 0, 0, me, 0);
  if (FAILED(DirectInput8Create(me, DIRECTINPUT_VERSION, IID_IDirectInput8W, (void **)&input, 0))) { printf("Windows game controllers are not available.\n"); getchar(); return 1; }
  WSADATA d; WSAStartup(MAKEWORD(2, 2), &d); SOCKET door = socket(AF_INET, SOCK_STREAM, 0); BOOL only = TRUE; setsockopt(door, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (char *)&only, sizeof only);
  sockaddr_in at = {}; at.sin_family = AF_INET; at.sin_port = htons(PORT); at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(door, (sockaddr *)&at, sizeof at) || listen(door, 4)) { printf("The wheel helper is already running in another window.\n"); getchar(); return 1; }
  printf("For a Ride wheel helper 2\n\nKeep this window open while you play. In the game: Controls, Steering wheel, Connect through the helper.\nClose this window when you are done.\n\n"); fflush(stdout);
  for (;;) { pump(); if (wait(door, 50) <= 0) continue; SOCKET s = accept(door, 0, 0); if (s == INVALID_SOCKET) continue; BOOL fast = TRUE; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&fast, sizeof fast); serve(s); shutdown(s, SD_BOTH); closesocket(s); }
}
