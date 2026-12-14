#!/usr/bin/env bash
# Builds a devkitARM-compatible tree from Ubuntu's arm-none-eabi-gcc and
# devkitPro's GitHub sources, for machines where devkitPro's pacman can't run.
# On a Mac or Windows with devkitPro installed, skip this and use theirs.
#   sudo apt-get install gcc-arm-none-eabi libnewlib-arm-none-eabi
#   tools/setup-toolchain.sh [/opt/devkitpro]
# On a Mac without devkitPro: unpack Arm's arm-none-eabi toolchain (developer.arm.com,
# "darwin-arm64-arm-none-eabi") anywhere and point ARM_TOOLCHAIN at it:
#   ARM_TOOLCHAIN=~/opt/arm-gnu-toolchain-14.2.rel1-darwin-arm64-arm-none-eabi tools/setup-toolchain.sh ~/opt/devkitpro
set -euo pipefail
DKP=${1:-/opt/devkitpro}
SRC=$DKP/src
DKA=$DKP/devkitARM
TC=${ARM_TOOLCHAIN:-/usr}
export PATH=$TC/bin:$PATH
mkdir -p "$SRC" "$DKA/bin" "$DKA/arm-none-eabi/lib" "$DKP/tools/bin"

clone() { [ -d "$SRC/$1" ] || git clone -q --depth 1 "https://github.com/devkitPro/$1" "$SRC/$1"; }
for r in libgba devkitarm-crtls devkitarm-rules gba-tools general-tools maxmod; do clone "$r"; done

# Toolchain binaries under devkitARM/bin, named as devkitARM names them.
for t in "$TC"/bin/arm-none-eabi-*; do ln -sf "$t" "$DKA/bin/$(basename "$t")"; done
# gcc and g++ must find gba.specs, the crt0 and the linker scripts, as devkitARM's do.
for t in gcc g++; do
  rm -f "$DKA/bin/arm-none-eabi-$t"
  printf '#!/bin/sh\nexec %s/bin/arm-none-eabi-%s -B%s/arm-none-eabi/lib "$@"\n' "$TC" "$t" "$DKA" > "$DKA/bin/arm-none-eabi-$t"
  chmod +x "$DKA/bin/arm-none-eabi-$t"
done

# Build rules (gba_rules, base_rules, base_tools).
cp "$SRC"/devkitarm-rules/*_rules "$SRC"/devkitarm-rules/base_tools "$DKA/"

# Startup code, linker scripts and specs for GBA carts.
( cd "$SRC/devkitarm-crtls"
  for f in gba_crt0 er_crt0; do arm-none-eabi-gcc -c -mthumb-interwork -o "$DKA/arm-none-eabi/lib/$f.o" "$f.s"; done
  cp gba*.ld gba*.specs "$DKA/arm-none-eabi/lib/" )
# gba.specs includes sync-none.specs, which devkitARM's gcc ships: here it links libsysbase.
printf '*lib:\n--start-group -lsysbase -lc --end-group\n' > "$DKA/arm-none-eabi/lib/sync-none.specs"

# Ubuntu's newlib has no devkitARM sys hooks: give it the few the specs ask for.
cat > "$SRC/syscalls.c" <<'C'
#include <sys/stat.h>
#include <errno.h>
extern char __eheap_start[], __eheap_end[];
char *fake_heap_start = 0, *fake_heap_end = 0;   /* crt0 sets these, as in devkitARM */
static char *brk_ = 0;
void *_sbrk(int n){
  char *lo = fake_heap_start ? fake_heap_start : __eheap_start;
  char *hi = fake_heap_end ? fake_heap_end : __eheap_end;
  if(!brk_) brk_ = lo;
  if(brk_ + n > hi){ errno = ENOMEM; return (void*)-1; }
  char *p = brk_; brk_ += n; return p;
}
int _write(int f,const char*b,int n){(void)f;(void)b;return n;}
int _read(int f,char*b,int n){(void)f;(void)b;(void)n;return 0;}
int _close(int f){(void)f;return -1;}
int _lseek(int f,int o,int w){(void)f;(void)o;(void)w;return 0;}
int _fstat(int f,struct stat*s){(void)f;s->st_mode=S_IFCHR;return 0;}
int _isatty(int f){(void)f;return 1;}
void _exit(int c){(void)c;for(;;);}
int _kill(int p,int s){(void)p;(void)s;return -1;}
int _getpid(void){return 1;}
C
arm-none-eabi-gcc -c -O2 -mthumb -mthumb-interwork -mcpu=arm7tdmi -o "$SRC/syscalls.o" "$SRC/syscalls.c"
arm-none-eabi-ar rcs "$DKA/arm-none-eabi/lib/libsysbase.a" "$SRC/syscalls.o"

# bin2s and friends, used by libgba's and the kernel's data rules.
for t in bin2s padbin raw2c; do [ -f "$SRC/general-tools/$t.c" ] && gcc -O2 -DPACKAGE_STRING=\"general-tools\" -DPACKAGE_VERSION=\"1\" -o "$DKP/tools/bin/$t" "$SRC/general-tools/$t.c"; done
# gbafix fixes the cart header checksum.
gcc -O2 -DPACKAGE_STRING=\"gba-tools\" -DPACKAGE_VERSION=\"1\" -o "$DKP/tools/bin/gbafix" "$SRC/gba-tools/src/gbafix.c"

export DEVKITPRO=$DKP DEVKITARM=$DKA PATH=$DKA/bin:$DKP/tools/bin:$PATH
# libgba and maxmod (GBA target only).
# console.c needs devkitARM's newlib (sys/iosupport.h); the kernel doesn't use it.
rm -f "$SRC/libgba/src/console.c"
make -s -C "$SRC/libgba" install DESTDIR= >/dev/null
make -s -C "$SRC/maxmod" -f Makefile gba >/dev/null 2>&1 || true
[ -f "$SRC/maxmod/lib/libmm.a" ] && { mkdir -p "$DKP/libgba/lib"; cp "$SRC/maxmod/lib/libmm.a" "$DKP/libgba/lib/"; cp "$SRC"/maxmod/include/*.h "$DKP/libgba/include/"; }

echo "devkitARM tree ready in $DKP"
