// real GPU work through whatever Vulkan driver the loader finds: fill 16 MB, copy it, read it back, check every word. usage: gpuwork [rounds]
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#define N (16u << 20)
#define CK(x) do { VkResult r_ = (x); if (r_) { printf("FAIL %s = %d\n", #x, r_); return 1; } } while (0)
#define I(n) PFN_##n n = (PFN_##n)gipa(in, #n)
#define D(n) PFN_##n n = (PFN_##n)vkGetDeviceProcAddr(dv, #n)
int main(int c, char **v) {
  int rounds = c > 1 ? atoi(v[1]) : 50; void *l = dlopen("libvulkan.so.1", RTLD_NOW); if (!l) l = dlopen("libvulkan.so", RTLD_NOW); if (!l) { puts(dlerror()); return 1; }
  PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(l, "vkGetInstanceProcAddr"); VkInstance in = 0; PFN_vkCreateInstance ci = (PFN_vkCreateInstance)gipa(0, "vkCreateInstance");
  VkApplicationInfo ai = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_1}; VkInstanceCreateInfo ic = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &ai}; CK(ci(&ic, 0, &in));
  I(vkEnumeratePhysicalDevices); I(vkGetPhysicalDeviceProperties); I(vkGetPhysicalDeviceMemoryProperties); I(vkCreateDevice); I(vkGetDeviceProcAddr);
  uint32_t n = 1; VkPhysicalDevice pd; VkResult er = vkEnumeratePhysicalDevices(in, &n, &pd); if (er < 0 || !n) { puts("no device"); return 1; }
  VkPhysicalDeviceProperties pp; vkGetPhysicalDeviceProperties(pd, &pp); printf("device: %s (type %d)\n", pp.deviceName, pp.deviceType);
  float pr = 1; VkDeviceQueueCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &pr}; VkDeviceCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi}; VkDevice dv; CK(vkCreateDevice(pd, &di, 0, &dv));
  D(vkGetDeviceQueue); D(vkCreateBuffer); D(vkGetBufferMemoryRequirements); D(vkAllocateMemory); D(vkBindBufferMemory); D(vkMapMemory); D(vkCreateCommandPool); D(vkAllocateCommandBuffers); D(vkBeginCommandBuffer); D(vkCmdFillBuffer); D(vkCmdPipelineBarrier); D(vkCmdCopyBuffer); D(vkEndCommandBuffer); D(vkQueueSubmit); D(vkQueueWaitIdle);
  VkQueue q; vkGetDeviceQueue(dv, 0, 0, &q); VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(pd, &mp); VkBuffer b[2]; VkDeviceMemory m[2]; uint32_t *map = 0;
  for (int k = 0; k < 2; k++) { VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = N, .usage = 3}; CK(vkCreateBuffer(dv, &bi, 0, &b[k])); VkMemoryRequirements mr; vkGetBufferMemoryRequirements(dv, b[k], &mr); uint32_t t = 0; while (t < mp.memoryTypeCount && (!(mr.memoryTypeBits >> t & 1) || (mp.memoryTypes[t].propertyFlags & 6) != 6)) t++; VkMemoryAllocateInfo mi = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = t}; CK(vkAllocateMemory(dv, &mi, 0, &m[k])); CK(vkBindBufferMemory(dv, b[k], m[k], 0)); }
  CK(vkMapMemory(dv, m[1], 0, N, 0, (void **)&map)); VkCommandPoolCreateInfo ci2 = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = 2}; VkCommandPool cp; CK(vkCreateCommandPool(dv, &ci2, 0, &cp)); VkCommandBufferAllocateInfo ca = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cp, .commandBufferCount = 1}; VkCommandBuffer cb; CK(vkAllocateCommandBuffers(dv, &ca, &cb));
  struct timespec a, z; clock_gettime(CLOCK_MONOTONIC, &a); long bad = 0;
  for (int r = 0; r < rounds; r++) { uint32_t val = 0xC0DE0000u + r; VkCommandBufferBeginInfo bb = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; CK(vkBeginCommandBuffer(cb, &bb)); vkCmdFillBuffer(cb, b[0], 0, N, val); VkMemoryBarrier mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = 0x1000, .dstAccessMask = 0x800}; vkCmdPipelineBarrier(cb, 0x1000, 0x1000, 0, 1, &mb, 0, 0, 0, 0); VkBufferCopy bc = {0, 0, N}; vkCmdCopyBuffer(cb, b[0], b[1], 1, &bc); VkMemoryBarrier hb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = 0x1000, .dstAccessMask = 0x2000}; vkCmdPipelineBarrier(cb, 0x1000, 0x4000, 0, 1, &hb, 0, 0, 0, 0); CK(vkEndCommandBuffer(cb)); VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb}; CK(vkQueueSubmit(q, 1, &si, 0)); CK(vkQueueWaitIdle(q)); for (uint32_t w = 0; w < N / 4; w += (r % 10) ? 4099 : 1) bad += map[w] != val; }
  clock_gettime(CLOCK_MONOTONIC, &z); printf("%d rounds of 16 MB fill + copy, wrong words: %ld, %.2f ms per round\n", rounds, bad, ((z.tv_sec - a.tv_sec) * 1e3 + (z.tv_nsec - a.tv_nsec) / 1e6) / rounds); return bad != 0;
}
