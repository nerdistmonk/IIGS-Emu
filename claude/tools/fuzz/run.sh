#!/bin/sh
# Fuzz the disk image readers, shared folder writes, guest block calls and the
# config.kegs and input.map parsers under ASan/UBSan.
# Usage: run.sh [SECONDS_PER_MODE] [WORKDIR]   (defaults: 60, /tmp/iigs-fuzz)
# Needs gcc and SDL3 on the path (". claude/env/env.sh"). Sixteen modes run up
# to two at a time. A failing input is saved as WORKDIR/crash/MODE-N; replay it
# with "cd WORKDIR && ./fuzz -r MODE crash/MODE-N". As root, the dynw and cfg
# modes drop to nobody so a bad write cannot damage the system.
secs=${1:-60}
work=${2:-/tmp/iigs-fuzz}
here=$(cd "$(dirname "$0")" && pwd)
src=$here/../../../src
san="-fsanitize=address,undefined -fno-sanitize-recover=undefined"

mkdir -p "$work" && cd "$work" || exit 1
rm -rf crash ./*.out
# CMake's compiler check cannot link the coverage hook, so it is skipped
CC=gcc cmake -S "$src" -B build -DCMAKE_BUILD_TYPE=Debug \
	-DCMAKE_C_COMPILER_WORKS=1 \
	-DCMAKE_C_FLAGS="-O1 -g -fno-omit-frame-pointer $san -fsanitize-coverage=trace-pc" \
	>cmake.log 2>&1 &&
	cmake --build build -j2 --target gsplus_core_sdl >build.log 2>&1 ||
	{ echo "core build failed, see $work/*.log"; exit 1; }

flags="-O1 -g $san -DSDL_AUDIO -DSDL_INPUT -I$src"
for f in sdl_driver sdl_snd_driver xbrz; do
	# shellcheck disable=SC2046
	gcc $flags -DGSPLUS_VERSION_STR='"fuzz"' -Dmain=emu_main_$f \
		$(pkg-config --cflags sdl3) -c "$src/$f.c" -o $f.o || exit 1
done
gcc $flags -Wall -Wextra -Wshadow -Wduplicated-cond -Wduplicated-branches \
	-Wlogical-op -c "$here/fuzz.c" -o fuzz.o || exit 1
# shellcheck disable=SC2046
gcc $san fuzz.o sdl_driver.o sdl_snd_driver.o xbrz.o build/libgsplus_core_sdl.a \
	$(pkg-config --libs sdl3) -lm -o fuzz || exit 1
python3 "$here/seeds.py" && ./fuzz -g >/dev/null 2>gen.log ||
	{ echo "seed generation failed, see $work/gen.log"; exit 1; }

export ASAN_OPTIONS=exitcode=77:allocator_may_return_null=1:max_allocation_size_mb=1024
export UBSAN_OPTIONS=halt_on_error=1:exitcode=78:print_stacktrace=1
one() {
	mode=$1
	shift
	nice ./fuzz "$mode" "$secs" "$@" >"$mode.out" 2>&1
}
one dsk dsk.seed & one nib nib.seed; wait
one woz5 woz5.seed & one woz3 woz3.seed; wait
one po po.seed & one 2mg 2mg.seed 2mg-dos.seed; wait
one dc dc.seed & one gz gz.seed gz-stored.seed gz-huff.seed; wait
one sdk sdk.seed sdk-lzw1.seed sdk-lzw2.seed &
one zip zip.seed zip-stored.seed; wait
one part part.seed & one as as.seed as-v1.seed; wait
one dynw dynw-all.seed dynw-[0-9]*.seed &
one smpt smpt.seed smpt-prodos.seed; wait
one cfg cfg.seed & one imap imap.seed; wait
rm -rf /dev/shm/fz-*
grep -h 'FAIL\|execs' ./*.out
