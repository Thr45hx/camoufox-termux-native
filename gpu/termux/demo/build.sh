cd "$(dirname "$0")" && glslc -O scene.frag -mfmt=c -o frag.inc && glslc -O tri.vert -mfmt=c -o vert.inc && clang -O2 -Wall demo.c -o demo -ltermuxgui -lvulkan
