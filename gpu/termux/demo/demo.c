// A Termux program that draws a 3D scene with Vulkan on the phone's GPU and shows it live in a Termux:GUI window, no copies: Termux:GUI hands out Android
// hardware buffers, the PowerVR driver renders straight into them.   build: see build.sh   run: gpu ./demo [seconds]
#include <dlfcn.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <termuxgui/termuxgui.h>
#define VK_USE_PLATFORM_ANDROID_KHR
#include <vulkan/vulkan.h>
static const uint32_t vs[] =
#include "vert.inc"
;
static const uint32_t fs[] =
#include "frag.inc"
;
#define NB 3
#define CK(x) do { VkResult r_ = (x); if (r_) { fprintf(stderr, "FAIL line %d: %d  %s\n", __LINE__, r_, #x); return 1; } } while (0)
#define TG(x) do { tgui_err e_ = (x); if (e_) { fprintf(stderr, "Termux:GUI line %d: error %d  %s\n", __LINE__, e_, #x); return 1; } } while (0)
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
int main(int argc, char **argv) {
  double secs = argc > 1 ? atof(argv[1]) : 30; const uint32_t W = 1008, H = 1344; signal(SIGPIPE, SIG_IGN);
  VkApplicationInfo ai = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_3}; VkInstanceCreateInfo ic = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &ai}; VkInstance in; CK(vkCreateInstance(&ic, 0, &in));
  uint32_t n = 1; VkPhysicalDevice pd; vkEnumeratePhysicalDevices(in, &n, &pd); VkPhysicalDeviceProperties pp; vkGetPhysicalDeviceProperties(pd, &pp); printf("GPU: %s\n", pp.deviceName);
  float pr = 1; VkDeviceQueueCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &pr}; VkPhysicalDeviceVulkan13Features f13 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .dynamicRendering = 1};
  const char *ex[] = {VK_ANDROID_EXTERNAL_MEMORY_ANDROID_HARDWARE_BUFFER_EXTENSION_NAME, VK_EXT_QUEUE_FAMILY_FOREIGN_EXTENSION_NAME}; VkDeviceCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &f13, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi, .enabledExtensionCount = 2, .ppEnabledExtensionNames = ex}; VkDevice d; CK(vkCreateDevice(pd, &di, 0, &d)); VkQueue q; vkGetDeviceQueue(d, 0, 0, &q);
  PFN_vkGetAndroidHardwareBufferPropertiesANDROID ahbp = (PFN_vkGetAndroidHardwareBufferPropertiesANDROID)vkGetDeviceProcAddr(d, "vkGetAndroidHardwareBufferPropertiesANDROID");
  VkShaderModule sm[2]; VkShaderModuleCreateInfo s0 = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof vs, .pCode = vs}, s1 = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = sizeof fs, .pCode = fs}; CK(vkCreateShaderModule(d, &s0, 0, &sm[0])); CK(vkCreateShaderModule(d, &s1, 0, &sm[1]));
  VkPushConstantRange pc = {VK_SHADER_STAGE_FRAGMENT_BIT, 0, 12}; VkPipelineLayoutCreateInfo pl = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .pushConstantRangeCount = 1, .pPushConstantRanges = &pc}; VkPipelineLayout lay; CK(vkCreatePipelineLayout(d, &pl, 0, &lay));
  VkFormat fmt = VK_FORMAT_R8G8B8A8_UNORM; VkPipelineRenderingCreateInfo ri = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = 1, .pColorAttachmentFormats = &fmt};
  VkPipelineShaderStageCreateInfo st[2] = {{.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = sm[0], .pName = "main"}, {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = sm[1], .pName = "main"}};
  VkPipelineVertexInputStateCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO}; VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
  VkViewport vp = {0, 0, W, H, 0, 1}; VkRect2D sc = {{0, 0}, {W, H}}; VkPipelineViewportStateCreateInfo vw = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .pViewports = &vp, .scissorCount = 1, .pScissors = &sc};
  VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .lineWidth = 1}; VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = 1}; VkPipelineColorBlendAttachmentState ba = {.colorWriteMask = 15}; VkPipelineColorBlendStateCreateInfo cb = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &ba};
  VkGraphicsPipelineCreateInfo gp = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .pNext = &ri, .stageCount = 2, .pStages = st, .pVertexInputState = &vi, .pInputAssemblyState = &ia, .pViewportState = &vw, .pRasterizationState = &rs, .pMultisampleState = &ms, .pColorBlendState = &cb, .layout = lay}; VkPipeline pipe; CK(vkCreateGraphicsPipelines(d, 0, 1, &gp, 0, &pipe));
  VkCommandPoolCreateInfo cpi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = 2}; VkCommandPool cp; CK(vkCreateCommandPool(d, &cpi, 0, &cp)); VkCommandBufferAllocateInfo cai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cp, .commandBufferCount = 1}; VkCommandBuffer c; CK(vkAllocateCommandBuffers(d, &cai, &c)); VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; VkFence fence; CK(vkCreateFence(d, &fi, 0, &fence));

  tgui_connection t; TG(tgui_connection_create(&t)); tgui_activity a; TG(tgui_activity_create(t, &a, TGUI_ACTIVITY_NORMAL, NULL, false)); tgui_view root, label, sv; TG(tgui_create_linear_layout(t, a, &root, NULL, TGUI_VIS_VISIBLE, false));
  TG(tgui_create_text_view(t, a, &label, &root, TGUI_VIS_VISIBLE, "starting...", false, false)); tgui_set_height(t, a, label, (tgui_view_size){.type = TGUI_VIEW_WRAP_CONTENT}); TG(tgui_create_surface_view(t, a, &sv, &root, TGUI_VIS_VISIBLE, false)); tgui_surface_view_config(t, a, sv, 0xff000000, TGUI_MISMATCH_CENTER_AXIS, TGUI_MISMATCH_CENTER_AXIS, 60);
  tgui_hardware_buffer hb[NB]; VkImage im[NB]; VkImageView iv[NB];
  for (int i = 0; i < NB; i++) {
    TG(tgui_hardware_buffer_create(t, &hb[i], TGUI_HARDWARE_BUFFER_FORMAT_RGBA8888, W, H, TGUI_HARDWARE_BUFFER_CPU_NEVER, TGUI_HARDWARE_BUFFER_CPU_NEVER));
    VkAndroidHardwareBufferFormatPropertiesANDROID fp = {.sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_FORMAT_PROPERTIES_ANDROID}; VkAndroidHardwareBufferPropertiesANDROID p = {.sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_PROPERTIES_ANDROID, .pNext = &fp}; CK(ahbp(d, hb[i].buffer, &p)); if (!i) printf("shared buffer: %llu bytes, Vulkan format %d\n", (unsigned long long)p.allocationSize, fp.format);
    VkExternalMemoryImageCreateInfo em = {.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO, .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID}; VkImageCreateInfo ii = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = &em, .imageType = VK_IMAGE_TYPE_2D, .format = fmt, .extent = {W, H, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = 1, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT}; CK(vkCreateImage(d, &ii, 0, &im[i]));
    VkImportAndroidHardwareBufferInfoANDROID ih = {.sType = VK_STRUCTURE_TYPE_IMPORT_ANDROID_HARDWARE_BUFFER_INFO_ANDROID, .buffer = hb[i].buffer}; VkMemoryDedicatedAllocateInfo da = {.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .pNext = &ih, .image = im[i]}; VkMemoryAllocateInfo mi = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &da, .allocationSize = p.allocationSize, .memoryTypeIndex = __builtin_ctz(p.memoryTypeBits)}; VkDeviceMemory m; CK(vkAllocateMemory(d, &mi, 0, &m)); CK(vkBindImageMemory(d, im[i], m, 0));
    VkImageViewCreateInfo vc = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = im[i], .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = fmt, .subresourceRange = {1, 0, 1, 0, 1}}; CK(vkCreateImageView(d, &vc, 0, &iv[i])); }
  double t0 = now(), tl = t0, gpu = 0; long fr = 0, lf = 0; int open = 1;
  while (open && now() - t0 < secs) {
    int i = fr % NB; double g0 = now(); VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = 1}; CK(vkBeginCommandBuffer(c, &bi));
    VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = im[i], .subresourceRange = {1, 0, 1, 0, 1}}; vkCmdPipelineBarrier(c, 1, 0x400, 0, 0, 0, 0, 0, 1, &b);
    VkRenderingAttachmentInfo at = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = iv[i], .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .storeOp = VK_ATTACHMENT_STORE_OP_STORE}; VkRenderingInfo rn = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = sc, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &at};
    vkCmdBeginRendering(c, &rn); vkCmdBindPipeline(c, 0, pipe); float u[3] = {W, H, (float)(now() - t0)}; vkCmdPushConstants(c, lay, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 12, u); vkCmdDraw(c, 3, 1, 0, 0); vkCmdEndRendering(c);
    VkImageMemoryBarrier e = b; e.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; e.dstAccessMask = 0; e.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; e.newLayout = VK_IMAGE_LAYOUT_GENERAL; e.srcQueueFamilyIndex = 0; e.dstQueueFamilyIndex = VK_QUEUE_FAMILY_FOREIGN_EXT; vkCmdPipelineBarrier(c, 0x400, 0x2000, 0, 0, 0, 0, 0, 1, &e); CK(vkEndCommandBuffer(c));
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &c}; CK(vkQueueSubmit(q, 1, &si, fence)); CK(vkWaitForFences(d, 1, &fence, 1, ~0ull)); vkResetFences(d, 1, &fence); gpu += now() - g0;
    if (tgui_surface_view_set_buffer(t, a, sv, &hb[i])) break;
    fr++; bool av = true; int shown = 0; while (av) { tgui_event ev; if (tgui_poll_event(t, &ev, &av)) { open = 0; break; } if (!av) break; if (ev.type == TGUI_EVENT_DESTROY) open = 0; if (ev.type == TGUI_EVENT_FRAME_COMPLETE) shown = 1; } (void)shown;
    double n1 = now(); if (n1 - tl > 1) { char s[160]; snprintf(s, sizeof s, "%.18s   %.0f fps   %.1f ms", pp.deviceName, (fr - lf) / (n1 - tl), gpu * 1e3 / (fr - lf)); tgui_set_text(t, a, label, s); printf("%.0f fps, %.1f ms per frame on the GPU\n", (fr - lf) / (n1 - tl), gpu * 1e3 / (fr - lf)); fflush(stdout); tl = n1; lf = fr; gpu = 0; } }
  printf("%ld frames in %.1f s\n", fr, now() - t0); tgui_activity_finish(t, a); tgui_connection_destroy(t); return 0; }
