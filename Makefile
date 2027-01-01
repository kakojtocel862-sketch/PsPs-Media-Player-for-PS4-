# PsPs Player.  Two worlds:
#   make test     - build and run parser tests + UI render on this PC (needs gcc, python3+Pillow)
#   make assets   - regenerate assets/ and sce_sys/param.sfo
#   make pkg      - build the PS4 package with OpenOrbis PS4 Toolchain (OO_PS4_TOOLCHAIN must be set)
#
# The pkg recipe follows the toolchain's sample Makefiles. If a tool name or flag differs in your
# release, copy the link/pkg steps from samples/graphics/Makefile and keep the SRC list below.

TITLE_ID   := PSPS00001
CONTENT_ID := IV0000-$(TITLE_ID)_00-PSPSPLAYER000000
SRC        := src/platform_orbis.c src/app.c src/gfx.c src/m3u.c

.PHONY: test assets pkg clean
test:
	gcc -Wall -Wextra -fsanitize=address,undefined -g tests/test_m3u.c src/m3u.c -o /tmp/psps_test_m3u
	/tmp/psps_test_m3u
	gcc -Wall -Wextra -fsanitize=address,undefined -g tests/host_render.c src/app.c src/gfx.c src/m3u.c -o /tmp/psps_host_render
	/tmp/psps_host_render tests/sample.m3u

assets:
	python3 tools/make_assets.py

ifdef OO_PS4_TOOLCHAIN
TC      := $(OO_PS4_TOOLCHAIN)
CFLAGS  := -target x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -Wall -isysroot $(TC) -isystem $(TC)/include
LDFLAGS := -m elf_x86_64 -pie --script $(TC)/link.x --eh-frame-hdr -L$(TC)/lib -lc -lkernel -lSceVideoOut -lScePad -lSceUserService -lSceSystemService -lSceSysmodule
OBJ     := $(patsubst src/%.c,build/%.o,$(SRC))

build/%.o: src/%.c
	@mkdir -p build
	clang $(CFLAGS) -c $< -o $@

pkg: assets $(OBJ)
	ld.lld $(TC)/lib/crt1.o $(OBJ) $(LDFLAGS) -o build/eboot.elf
	$(TC)/bin/linux/create-fself -in=build/eboot.elf -out=build/eboot.oelf --eboot=build/eboot.bin --paid 0x3800000000000011
	rm -rf build/pkg
	mkdir -p build/pkg/sce_sys/about build/pkg/sce_module build/pkg/assets
	cp -r sce_sys/. build/pkg/sce_sys/
	cp -r assets/. build/pkg/assets/
	cp build/eboot.bin build/pkg/eboot.bin
	# OpenOrbis-приложение должно нести в пакете пустые runtime-модули libc/libSceFios2,
	# иначе PS4 считает установленное приложение повреждённым и не запускает его.
	# В разных релизах тулчейна они лежат в src/modules или bin/data/modules.
	@set -e; for m in libc.prx libSceFios2.prx; do \
	  f=$$(find "$(TC)/src/modules" "$(TC)/bin/data/modules" "$(TC)/samples" -name "$$m" -print -quit 2>/dev/null || true); \
	  test -n "$$f" || { echo "ERROR: $$m not found in $(TC)"; exit 1; }; \
	  cp "$$f" build/pkg/sce_module/; \
	done
	cd build/pkg && $(TC)/bin/linux/create-gp4 -out pkg.gp4 --content-id=$(CONTENT_ID) --files "$$(find . -type f | sed 's|^\./||' | tr '\n' ' ')"
	cd build/pkg && DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1 $(TC)/bin/linux/PkgTool.Core pkg_build pkg.gp4 ..
	@ls -l build/*.pkg
else
pkg:
	@echo "Set OO_PS4_TOOLCHAIN to your OpenOrbis PS4 Toolchain directory"; exit 1
endif

clean:
	rm -rf build
