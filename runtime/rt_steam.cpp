// Offline stand-in for steam_api64.dll. The game talks to nobody: no other games, no achievements, no cloud files.
// DLC is off.
#include "rt.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
static const u64 USER = 76561197960265729ull;  // a neutral local user number; names the save folder
static u8 g_face[64][16];                       // what the game gets as interface pointers; only ever handed back to us
std::atomic<int> g_padType{3};                 // what Steam Input would call the gamepad: 3 Xbox One, 5 PS4, 10 Switch Pro
static const u32 APP = 1368030;  // Anno: Mutationem
static bool ownDlc(u32) { return false; }  // DLC off
u64 steam_proc(const std::string& n) {
  if (n.rfind("Steam", 0)) return 0;
  static std::unordered_map<std::string, u64> made; static std::mutex m; std::lock_guard<std::mutex> l(m); auto it = made.find(n); if (it != made.end()) return it->second;
  u64 r = 0; bool log = false;
  if (n == "SteamAPI_Init" || n == "SteamAPI_InitSafe" || n == "SteamAPI_IsSteamRunning" || n == "SteamAPI_GetHSteamPipe" || n == "SteamAPI_GetHSteamUser") r = 1;
  else if (n == "SteamInternal_CreateInterface" || n == "SteamInternal_FindOrCreateUserInterface" || n.rfind("SteamAPI_ISteamClient_GetISteam", 0) == 0) r = (u64)g_face[made.size() % 64];
  else if (n == "SteamAPI_ISteamUser_GetSteamID") r = USER;
  else if (n == "SteamAPI_ISteamUser_BLoggedOn") r = 0;
  else if (n == "SteamAPI_ISteamUtils_GetAppID") r = APP;
  else log = n.find("RunFrame") == std::string::npos && n.find("RunCallbacks") == std::string::npos;
  if (n == "SteamAPI_ISteamApps_BIsDlcInstalled" || n == "SteamAPI_ISteamApps_BIsSubscribedApp") return made[n] = thunk_new(n, [](Ctx* c) { u32 a = (u32)c->gpr[RDX]; c->gpr[RAX] = a == APP || ownDlc(a); static std::atomic<int> k{0}; if (k++ < 12) rlog("steam stand-in: DLC %u -> %d", a, (int)c->gpr[RAX]); });
  if (n == "SteamAPI_ISteamApps_GetInstalledDepots") return made[n] = thunk_new(n, [](Ctx* c) {
    u32 n = 0; (void)ownDlc;
    c->gpr[RAX] = n; });
  if (n == "SteamAPI_ISteamInput_GetConnectedControllers") return made[n] = thunk_new(n, [](Ctx* c) { if (u64* o = (u64*)c->gpr[RDX]) o[0] = 1; c->gpr[RAX] = 1; });
  if (n == "SteamAPI_ISteamInput_GetInputTypeForHandle") return made[n] = thunk_new(n, [](Ctx* c) { c->gpr[RAX] = (u64)g_padType.load(); });
  return made[n] = thunk_new(n, [n, r, log](Ctx* c) { if (log) { static std::atomic<int> k{0}; if (k++ < 80) rlog("steam stand-in: %s -> 0", n.c_str()); } c->gpr[RAX] = r; });
}
