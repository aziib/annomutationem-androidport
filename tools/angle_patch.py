# Lets the app give ANGLE the Vulkan driver to use (a custom driver opened with libadrenotools):
# the environment variable ANGLE_VK_GIPA holds the address of that driver's vkGetInstanceProcAddr, in hex.
import sys
p = sys.argv[1] + '/src/libANGLE/renderer/vulkan/vk_renderer.cpp'
s = open(p, encoding='utf-8').read()
a = '        // Set all vk* function ptrs\n'
assert s.count(a) == 1, 'vk_renderer.cpp changed, patch needs an update'
s = s.replace(a, '''        if (const char *gipa = getenv("ANGLE_VK_GIPA"))
        {
            if (*gipa)
            {
                vulkanLoaderGetInstanceProcAddr =
                    reinterpret_cast<PFN_vkGetInstanceProcAddr>(strtoull(gipa, nullptr, 16));
            }
        }
''' + a)
if '#include <cstdlib>' not in s:
    s = s.replace('#include "libANGLE/renderer/vulkan/vk_renderer.h"', '#include "libANGLE/renderer/vulkan/vk_renderer.h"\n#include <cstdlib>', 1)
open(p, 'w', encoding='utf-8').write(s)
print('patched', p)
