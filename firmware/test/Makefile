# Tests that run on a computer. From the top of the repo:
#
#   make -C firmware/test          everything, about half a minute
#   make -C firmware/test quick    without the large photos and the real FAT code
#   make -C firmware/test fat-all  many more power cuts, a minute or more
#
# Needs a C compiler, libjpeg-turbo and OpenSSL 3. Node is optional. The power
# cuts on the frame's own FAT code also need ESP-IDF, see ../README.md.

CORE := ../components/photo_core
BUILD := build
comma := ,
CC ?= cc

-include $(BUILD)/config.mk

WARN := -std=gnu11 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror
INC := -I$(CORE)/include -I$(CORE)/port_host -I. $(LIB_CFLAGS)
CORE_SRC := $(wildcard $(CORE)/src/*.c) $(wildcard $(CORE)/port_host/*.c)
HEADERS := $(wildcard $(CORE)/include/*.h $(CORE)/port_host/*.h *.h)
TEST_SRC := main.c samples.c memfat.c power_cuts.c $(wildcard test_*.c)
# Homebrew's library has assembler parts without a platform note, which is harmless.
QUIET_LD := $(if $(filter Darwin,$(shell uname -s)),-Wl$(comma)-w)
SANITIZE := -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer

# The FAT code comes from ESP-IDF, loaded in this terminal or where the README
# puts it. It is compiled as it is, without our stricter warnings.
FATFS := $(or $(IDF_PATH),$(HOME)/esp/esp-idf-v6.0.3)/components/fatfs
FAT_INC := -Ifat/include -isystem $(FATFS)/src -isystem $(FATFS)/diskio
FAT_OBJ := $(BUILD)/fat/ff.o $(BUILD)/fat/ffunicode.o $(BUILD)/fat/ffsystem.o
FAT_SRC := fat/fat_tests.c fat/ram_card.c power_cuts.c samples.c $(CORE)/port_esp/pf_fs_fatfs.c
vpath %.c $(FATFS)/port/linux $(FATFS)/src

.PHONY: all quick vectors large fat fat-all clean
all: quick large fat
	@echo "All tests passed$(SKIPPED). Tested on a computer only, not on a frame."

quick: vectors $(BUILD)/tests
	$(BUILD)/tests

# The shared test vectors still match the script that makes them.
vectors:
	@if command -v node >/dev/null; then node ../../docs/test-vectors/generate.mjs --check; \
	else echo "Node not found, skipping the check of generate.mjs"; fi

# JSIMD_FORCENONE turns off the fast paths of desktop processors, which the
# frame does not have. The same C code runs here and there.
large: $(BUILD)/large_photos
	JSIMD_FORCENONE=1 $(BUILD)/large_photos

ifneq ($(wildcard $(FATFS)/src/ff.c),)
fat: $(BUILD)/fat_tests
	$(BUILD)/fat_tests
fat-all: $(BUILD)/fat_tests
	$(BUILD)/fat_tests all
else
SKIPPED := , except the skipped ones
fat fat-all:
	@echo "SKIPPED: power cuts on the frame's FAT code. ESP-IDF is not in $(FATFS:/components/fatfs=)"
endif

$(BUILD)/config.mk: find_libs.sh
	@mkdir -p $(BUILD)
	@CC="$(CC)" ./find_libs.sh $@

$(BUILD)/tests: $(TEST_SRC) $(CORE_SRC) $(HEADERS) $(BUILD)/config.mk Makefile
	$(CC) $(ARCH_FLAGS) -g -O1 $(WARN) $(SANITIZE) $(INC) $(TEST_SRC) $(CORE_SRC) $(LIB_LDLIBS) -lm $(QUIET_LD) -o $@

$(BUILD)/fat/%.o: %.c $(wildcard fat/include/*.h fat/include/*/*.h) $(BUILD)/config.mk Makefile
	@mkdir -p $(BUILD)/fat
	$(CC) $(ARCH_FLAGS) -g -O2 -w -fsanitize=address -fno-omit-frame-pointer $(FAT_INC) -c $< -o $@

$(BUILD)/fat_tests: $(FAT_SRC) $(FAT_OBJ) $(CORE_SRC) $(HEADERS) $(wildcard fat/*.h) $(BUILD)/config.mk Makefile
	$(CC) $(ARCH_FLAGS) -g -O2 $(WARN) $(SANITIZE) -I$(CORE)/port_esp $(FAT_INC) $(INC) $(FAT_SRC) $(CORE_SRC) $(FAT_OBJ) $(LIB_LDLIBS) -lm $(QUIET_LD) -o $@

$(BUILD)/large_photos: large_photos.c samples.c $(CORE_SRC) $(HEADERS) $(BUILD)/config.mk Makefile
	$(CC) $(ARCH_FLAGS) -g -O2 $(WARN) $(INC) large_photos.c samples.c $(CORE_SRC) $(LIB_LDLIBS) -lm $(QUIET_LD) -o $@

clean:
	rm -rf $(BUILD)
