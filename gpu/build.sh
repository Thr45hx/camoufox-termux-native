#!/data/data/com.termux/files/usr/bin/bash
# Build the GPU parts.   usage: gpu/build.sh camoufox [CAMOUFOX_DIR]   |   gpu/build.sh termux
#   camoufox: Vulkan shim for glibc programs + the glxtest helper, installed into the Camoufox folder (default ~/browsers/camoufox)
#   termux  : Vulkan driver for normal Termux programs + the `gpu` command
# Needs: pkg install clang vulkan-headers vulkan-loader-generic mesa ; for camoufox also Termux's glibc gcc (glibc-repo, gcc-glibc) and patchelf.
set -euo pipefail
H="$(cd "$(dirname "$0")" && pwd)"; P="${PREFIX:-/data/data/com.termux/files/usr}"
case "${1:-}" in
camoufox)
  CF="${2:-$HOME/browsers/camoufox}"; [ -d "$CF/debian-lib" ] || { echo "no debian-lib in $CF" >&2; exit 1; }
  export PATH="$P/glibc/bin:$PATH"; unset LD_PRELOAD; GCC="${GCC:-$P/glibc/bin/gcc}"; LDSO="$CF/debian-lib/ld-linux-aarch64.so.1"
  "$GCC" -O2 -shared -fPIC -Wl,-soname,libvulkan_g6_glibc.so -Wl,-z,nodelete "$H/vk_powervr_shim.c" "$H/mini_linker.c" -o "$CF/libvulkan_g6_glibc.so" -ldl
  "$GCC" -O2 "$H/glxtest.c" -o "$CF/run-bin/glxtest" -ldl -l:ld-linux-aarch64.so.1
  "$P/bin/patchelf" --set-interpreter "$LDSO" "$CF/run-bin/glxtest"
  printf '{"file_format_version":"1.0.1","ICD":{"library_path":"%s","api_version":"1.4.317"}}\n' "$CF/libvulkan_g6_glibc.so" > "$CF/g6_glibc_icd.json"
  printf '{"file_format_version":"1.0.0","ICD":{"library_path":"%s"}}\n' "$CF/debian-lib/libEGL_mesa.so.0" > "$CF/egl_mesa.json"
  for l in libEGL_mesa.so.0 dri/zink_dri.so; do "$LDSO" --library-path "$CF/debian-lib:$CF/gl-lib" --list "$CF/debian-lib/$l" 2>&1 | grep -E "not found|cannot open" | sed "s|^|missing for $l: |" || true; done
  echo "done: $CF. Missing libraries, if listed, go into $CF/gl-lib (see README)";;
termux)
  V="$P/lib/vk-powervr"; mkdir -p "$V"
  clang -O2 -Wall -fPIC -shared -fvisibility=hidden "$H/termux/vk_powervr_icd_bionic.c" -o "$V/libvk_powervr_icd.so" -ldl
  printf '{"file_format_version":"1.0.1","ICD":{"library_path":"%s","api_version":"1.4.0"}}\n' "$V/libvk_powervr_icd.so" > "$V/icd.json"
  install -m755 "$H/termux/gpu" "$P/bin/gpu"; echo "done: try  gpu  and  gpu <program>";;
*) sed -n 2,5p "$0"; exit 1;;
esac
