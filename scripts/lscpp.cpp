// Compilateur LiteScript C++ (src/script/compiler.cpp) en ligne de commande,
// pour comparer son bytecode à celui du compilateur JS :
//
//   lscpp source.lsc sortie.lsb      -> 0 si compilé ; sinon « ERREUR l:c message »
//
// Construit par scripts/lsc-compare-test.sh (hors Makefile).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "script/compiler.h"

using namespace lw::script;

static uint8_t s_imageBuffer[1 << 21];
static uint8_t s_out[1 << 20];
static Node s_nodes[60000];
static SourceName s_globals[256];
static SourceName s_functions[256];

int main(int argc, char** argv) {
  if (argc < 3) {
    fprintf(stderr, "usage : lscpp source.lsc sortie.lsb\n");
    return 2;
  }
  FILE* f = fopen(argv[1], "rb");
  if (!f) return 2;
  static char raw[1 << 20], src[1 << 20];
  int n = (int)fread(raw, 1, sizeof(raw) - 1, f);
  fclose(f);
  // Comme le JS : \r\n et \r deviennent \n.
  int m = 0;
  for (int i = 0; i < n; i++) {
    if (raw[i] == '\r') {
      src[m++] = '\n';
      if (i + 1 < n && raw[i + 1] == '\n') i++;
    } else {
      src[m++] = raw[i];
    }
  }
  ImageLimits limits{255, 4096, 128, 900000, 140000, 140000};
  Image image;
  if (!image.init(s_imageBuffer, sizeof(s_imageBuffer), limits)) {
    fprintf(stderr, "image trop petite\n");
    return 2;
  }
  Compiler::Workspace ws{s_nodes, (int)(sizeof(s_nodes) / sizeof(s_nodes[0])), nullptr, s_globals, s_functions};
  CompileError err;
  uint32_t size = 0;
  if (!Compiler::compileProgram(src, m, image, ws, s_out, sizeof(s_out), size, err)) {
    printf("ERREUR %d:%d %s\n", err.line, err.column, err.message);
    return 1;
  }
  FILE* o = fopen(argv[2], "wb");
  if (!o) return 2;
  fwrite(s_out, 1, size, o);
  fclose(o);
  return 0;
}
