// Stand-in for Firefox's `glxtest` helper, which the Camoufox release does not ship. Without it Firefox treats the GPU as unusable and turns WebGL off.
// It opens an EGL context without a window (Mesa: zink on the PowerVR Vulkan shim) and reports what it finds as KEY\nVALUE\n lines.
// usage (by Firefox): glxtest -f <fd> [-w]
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
typedef void *P; typedef int I; typedef unsigned U;
static int fd = 1;
static void rec(const char *k, const char *v) { dprintf(fd, "%s\n%s\n", k, v); }
int main(int c, char **a) {
  for (int i = 1; i < c; i++) if (!strcmp(a[i], "-f") && i + 1 < c) fd = atoi(a[++i]);
  P e = dlopen("libEGL.so.1", RTLD_NOW), g = dlopen("libGLESv2.so.2", RTLD_NOW); if (!e || !g) { rec("ERROR", "no libEGL / libGLESv2"); return 1; }
  P (*gp)(const char *) = (P(*)(const char *))dlsym(e, "eglGetProcAddress"); P (*pd)(U, P, const I *) = (P(*)(U, P, const I *))gp("eglGetPlatformDisplayEXT");
  U (*in)(P, I *, I *) = (U(*)(P, I *, I *))dlsym(e, "eglInitialize"); U (*ba)(U) = (U(*)(U))dlsym(e, "eglBindAPI"); U (*cc)(P, const I *, P *, I, I *) = (U(*)(P, const I *, P *, I, I *))dlsym(e, "eglChooseConfig");
  P (*cx)(P, P, P, const I *) = (P(*)(P, P, P, const I *))dlsym(e, "eglCreateContext"); U (*mc)(P, P, P, P) = (U(*)(P, P, P, P))dlsym(e, "eglMakeCurrent"); const char *(*gs)(U) = (const char *(*)(U))dlsym(g, "glGetString");
  I x, y, n = 0, ca[] = {0x3040, 0x40, 0x3033, 0, 0x3038}, at[] = {0x3098, 3, 0x3038}; P cf = 0, d = pd ? pd(0x31DD, 0, 0) : 0, k;
  if (!d || !in(d, &x, &y) || !ba(0x30A0)) { rec("ERROR", "eglInitialize failed"); return 1; }
  cc(d, ca, &cf, 1, &n); k = cx(d, n ? cf : 0, 0, at); if (!k || !mc(d, 0, 0, k)) { rec("ERROR", "no EGL context"); return 1; }
  const char *r = gs(0x1F01); int soft = !r || strstr(r, "llvmpipe") || strstr(r, "softpipe");
  rec("VENDOR", gs(0x1F00)); rec("RENDERER", r); rec("VERSION", gs(0x1F02)); rec("TFP", "TRUE"); rec("MESA_ACCELERATED", soft ? "FALSE" : "TRUE"); rec("DRI_DRIVER", soft ? "swrast" : "zink"); rec("TEST_TYPE", "EGL");
  fsync(fd); _exit(0);
}
