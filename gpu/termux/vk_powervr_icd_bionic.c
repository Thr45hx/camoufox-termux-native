// Vulkan ICD for Termux (bionic) programs: the phone's own PowerVR driver behind the normal Khronos loader.
//
// Android ships its Vulkan driver as a HAL module (/vendor/lib64/hw/vulkan.*.so), not as an ICD, and /system/lib64/libvulkan.so only works inside
// app processes. This opens the HAL directly. No handle wrapping is needed: the HAL's dispatchable objects start with HWVULKAN_DISPATCH_MAGIC, which is
// the same value as the loader's ICD_LOADER_MAGIC, and both sides let the loader overwrite that word.
//
// The driver is opened in Android's "sphal" linker namespace, so its libraries never mix with Termux's: no LD_LIBRARY_PATH needed.
// Mapped on a Pixel 11 (Tensor G6, PowerVR C-Series): HAL id "vk0", device function pointers at +0x78 / +0x80 / +0x88.
#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <android/dlext.h>
#include <vulkan/vulkan.h>
#include <vulkan/vk_icd.h>

typedef struct hw_module hw_module;
struct hw_module { uint32_t tag; uint16_t api, hal; const char *id, *name, *author; struct { int (*open)(const hw_module *, const char *, void **); } *methods; };

static PFN_vkEnumerateInstanceExtensionProperties p_exts;
static PFN_vkCreateInstance p_create;
static PFN_vkGetInstanceProcAddr p_gipa;
static pthread_once_t once = PTHREAD_ONCE_INIT;

static void fail(const char *what) { if (getenv("VK_POWERVR_DEBUG")) fprintf(stderr, "[vk_powervr] %s: %s\n", what, dlerror() ?: ""); }

static void init(void) {
  const char *path = getenv("VK_POWERVR_HAL"); if (!path) path = "/vendor/lib64/hw/vulkan.powervr.so";
  void *a = dlopen("libdl_android.so", RTLD_NOW);
  struct android_namespace_t *(*get)(const char *) = a ? dlsym(a, "android_get_exported_namespace") : NULL, *ns = get ? get("sphal") : NULL;
  void *h = NULL;
  if (ns) { android_dlextinfo x = {.flags = ANDROID_DLEXT_USE_NAMESPACE, .library_namespace = ns}; h = android_dlopen_ext(path, RTLD_NOW | RTLD_LOCAL, &x); }
  if (!h) { fail("sphal"); h = dlopen(path, RTLD_NOW | RTLD_LOCAL); }
  if (!h) { fail(path); return; }
  const hw_module *m = dlsym(h, "HMI"); void *dev = NULL;
  if (!m || m->tag != 0x48574d54 || m->methods->open(m, "vk0", &dev) || !dev) { fail("HAL open"); return; }
  p_exts = *(PFN_vkEnumerateInstanceExtensionProperties *)((char *)dev + 0x78);
  p_create = *(PFN_vkCreateInstance *)((char *)dev + 0x80);
  p_gipa = *(PFN_vkGetInstanceProcAddr *)((char *)dev + 0x88);
}

static VKAPI_ATTR VkResult VKAPI_CALL inst_version(uint32_t *v) { *v = VK_API_VERSION_1_4; return VK_SUCCESS; }
static VKAPI_ATTR VkResult VKAPI_CALL inst_layers(uint32_t *n, VkLayerProperties *p) { (void)p; *n = 0; return VK_SUCCESS; }

__attribute__((visibility("default"))) VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance i, const char *n) {
  pthread_once(&once, init); if (!p_gipa) return NULL;
  if (!strcmp(n, "vkCreateInstance")) return (PFN_vkVoidFunction)p_create;
  if (!strcmp(n, "vkEnumerateInstanceExtensionProperties")) return (PFN_vkVoidFunction)p_exts;
  if (!strcmp(n, "vkEnumerateInstanceVersion")) return (PFN_vkVoidFunction)inst_version;
  if (!strcmp(n, "vkEnumerateInstanceLayerProperties")) return (PFN_vkVoidFunction)inst_layers;
  if (!strcmp(n, "vkGetInstanceProcAddr")) return (PFN_vkVoidFunction)vk_icdGetInstanceProcAddr;
  return i ? p_gipa(i, n) : NULL;
}
__attribute__((visibility("default"))) VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetPhysicalDeviceProcAddr(VkInstance i, const char *n) { (void)i; (void)n; return NULL; }
__attribute__((visibility("default"))) VKAPI_ATTR VkResult VKAPI_CALL vk_icdNegotiateLoaderICDInterfaceVersion(uint32_t *v) { if (*v > 5) *v = 5; pthread_once(&once, init); return p_gipa ? VK_SUCCESS : VK_ERROR_INCOMPATIBLE_DRIVER; }
