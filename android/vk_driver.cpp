// Vulkan renderer only (libmain_vk.so): the game's OpenGL ES drawing runs on ANGLE, which runs on Vulkan.
// With a custom driver (a zip the player imported, such as Turnip), libadrenotools opens that driver in place of the system one,
// and ANGLE is told its vkGetInstanceProcAddr through ANGLE_VK_GIPA (see tools/angle_patch.py). This runs when the library loads,
// before anything touches EGL. The Java side sets ANNO_DRIVER_DIR (ends in /), ANNO_DRIVER_LIB and ANNO_NATIVE_DIR.
#include <adrenotools/driver.h>
#include <android/log.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <string>

std::string g_driverNote = "Vulkan (system driver)";
__attribute__((constructor)) static void pickDriver() {
  const char* dir = getenv("ANNO_DRIVER_DIR"); const char* lib = getenv("ANNO_DRIVER_LIB"); const char* hooks = getenv("ANNO_NATIVE_DIR");
  if (!dir || !*dir || !lib || !*lib || !hooks) return;
  void* h = adrenotools_open_libvulkan(RTLD_NOW, ADRENOTOOLS_DRIVER_CUSTOM, nullptr, (std::string(hooks) + "/").c_str(), dir, lib, nullptr, nullptr);
  void* gipa = h ? dlsym(h, "vkGetInstanceProcAddr") : nullptr;
  if (!gipa) { g_driverNote = std::string("Vulkan: the custom driver ") + lib + " did not load (" + (h ? "no vkGetInstanceProcAddr" : dlerror() ? dlerror() : "adrenotools failed") + "), using the system driver"; __android_log_print(ANDROID_LOG_WARN, "anno", "%s", g_driverNote.c_str()); return; }
  char v[32]; snprintf(v, sizeof v, "%llx", (unsigned long long)(uintptr_t)gipa); setenv("ANGLE_VK_GIPA", v, 1);
  g_driverNote = std::string("Vulkan with the custom driver ") + lib;
  __android_log_print(ANDROID_LOG_INFO, "anno", "%s", g_driverNote.c_str());
}
