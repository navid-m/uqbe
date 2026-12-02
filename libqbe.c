#include "all.h"
#include "libqbe.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* QBE's standalone driver owns these globals in main.c.  The library build
 * deliberately excludes main.c, so provide the same storage here. */
Target T;
char debug['Z' + 1];
int cpu_native;
int cpu_bmi2;
int cpu_avx;
int emitdbg;

extern Target T_amd64_sysv;
extern Target T_amd64_apple;
extern Target T_amd64_win;
extern Target T_arm64;
extern Target T_arm64_apple;
extern Target T_arm64_win;
extern Target T_rv64;

static Target *qbe_targets[] = {
    &T_amd64_sysv, &T_amd64_apple, &T_amd64_win, &T_arm64,
    &T_arm64_apple, &T_arm64_win,   &T_rv64,       0,
};

static const char *default_target_name(void) {
#if defined(_WIN32)
#if defined(_M_ARM64) || defined(__aarch64__)
  return "arm64_win";
#else
  return "amd64_win";
#endif
#elif defined(__APPLE__)
#if defined(__aarch64__) || defined(__arm64__)
  return "arm64_apple";
#else
  return "amd64_apple";
#endif
#else
#if defined(__aarch64__) || defined(__arm64__)
  return "arm64";
#elif defined(__riscv) && __riscv_xlen == 64
  return "rv64";
#else
  return "amd64_sysv";
#endif
#endif
}

static Target *find_target(const char *name) {
  Target **t;

  if (!name || !*name)
    name = default_target_name();
  for (t = qbe_targets; *t; t++)
    if (strcmp(name, (*t)->name) == 0)
      return *t;
  return 0;
}

const char *qbe_default_target(void) { return default_target_name(); }

int qbe_target_supported(const char *name) {
  return find_target(name) != 0;
}

const char *qbe_target_list(void) {
  return "amd64_sysv amd64_apple amd64_win arm64 arm64_apple arm64_win rv64";
}

static FILE *outf;

static void lib_data(Dat *d) {
  emitdat(d, outf);
  if (d->type == DEnd) {
    fputs("/* end data */\n\n", outf);
    freeall();
  }
}

static void lib_func(Fn *fn) {
  uint n;

  T.abi0(fn);
  fillcfg(fn);
  filluse(fn);
  promote(fn);
  filluse(fn);
  ssa(fn);
  filluse(fn);
  ssacheck(fn);
  fillalias(fn);
  loadopt(fn);
  filluse(fn);
  fillalias(fn);
  coalesce(fn);
  filluse(fn);
  filldom(fn);
  ssacheck(fn);
  gvn(fn);
  fillcfg(fn);
  simplcfg(fn);
  filluse(fn);
  filldom(fn);
  gcm(fn);
  filluse(fn);
  ssacheck(fn);
  if (T.cansel) {
    ifconvert(fn);
    fillcfg(fn);
    filluse(fn);
    filldom(fn);
    ssacheck(fn);
  }
  T.abi1(fn);
  simpl(fn);
  fillcfg(fn);
  filluse(fn);
  T.isel(fn);
  fillcfg(fn);
  filllive(fn);
  fillloop(fn);
  fillcost(fn);
  spill(fn);
  rega(fn);
  fillcfg(fn);
  simpljmp(fn);
  fillcfg(fn);
  assert(fn->rpo[0] == fn->start);
  for (n = 0;; n++)
    if (n == fn->nblk - 1) {
      fn->rpo[n]->link = 0;
      break;
    } else
      fn->rpo[n]->link = fn->rpo[n + 1];
  T.emitfn(fn, outf);
  emitdbgfnfin(fn->name, outf);
  fprintf(outf, "/* end function %s */\n\n", fn->name);
  freeall();
}

static void lib_dbgfile(char *fn) { (void)fn; }

static int compile(FILE *in, const char *path, const char *out_path,
                   const char *target_name) {
  Target *target;
  FILE *out;
  int close_out;

  target = find_target(target_name);
  if (!target) {
    fprintf(stderr, "qbe: unknown target '%s'\n", target_name ? target_name : "");
    return 1;
  }

  if (!out_path || strcmp(out_path, "-") == 0) {
    out = stdout;
    close_out = 0;
  } else {
    out = fopen(out_path, "wb");
    if (!out) {
      fprintf(stderr, "qbe: cannot open '%s': %s\n", out_path,
              strerror(errno));
      return 1;
    }
    close_out = 1;
  }

  T = *target;
  outf = out;
  emitdbg = 0;
  memset(debug, 0, sizeof(debug));

  parse(in, (char *)(path ? path : "<xyz>"), lib_dbgfile, lib_data, lib_func);
  T.emitfin(outf);
  emitdbgfin(outf);

  if (close_out && fclose(out) != 0) {
    fprintf(stderr, "qbe: cannot write '%s': %s\n", out_path,
            strerror(errno));
    return 1;
  }
  return 0;
}

int qbe_compile_file(const char *in_path, const char *out_path,
                     const char *target_name) {
  FILE *in;
  int rc;

  in = fopen(in_path, "rb");
  if (!in) {
    fprintf(stderr, "qbe: cannot open '%s': %s\n", in_path,
            strerror(errno));
    return 1;
  }
  rc = compile(in, in_path, out_path, target_name);
  fclose(in);
  return rc;
}

int qbe_compile_buffer(const char *src, size_t len, const char *out_path,
                       const char *target_name) {
  FILE *in;
  int rc;

  in = tmpfile();
  if (!in) {
    fprintf(stderr, "qbe: cannot create temporary input: %s\n",
            strerror(errno));
    return 1;
  }
  if (len && fwrite(src, 1, len, in) != len) {
    fprintf(stderr, "qbe: cannot write temporary input\n");
    fclose(in);
    return 1;
  }
  rewind(in);
  rc = compile(in, "<xyz>", out_path, target_name);
  fclose(in);
  return rc;
}
