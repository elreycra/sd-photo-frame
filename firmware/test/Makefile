# Tests that run on a computer. From the top of the repo:
#
#   make -C firmware/test          everything, about 10 seconds
#   make -C firmware/test quick    without the large photos
#
# Needs a C compiler, libjpeg-turbo and OpenSSL 3. Node is optional.

CORE := ../components/photo_core
BUILD := build
comma := ,
CC ?= cc

-include $(BUILD)/config.mk

WARN := -std=gnu11 -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Werror
INC := -I$(CORE)/include -I$(CORE)/port_host -I. $(LIB_CFLAGS)
CORE_SRC := $(wildcard $(CORE)/src/*.c) $(wildcard $(CORE)/port_host/*.c)
HEADERS := $(wildcard $(CORE)/include/*.h $(CORE)/port_host/*.h *.h)
TEST_SRC := main.c samples.c memfat.c $(wildcard test_*.c)
# Homebrew's library has assembler parts without a platform note, which is harmless.
QUIET_LD := $(if $(filter Darwin,$(shell uname -s)),-Wl$(comma)-w)
SANITIZE := -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer

.PHONY: all quick vectors large clean
all: quick large
	@echo "All tests passed. Tested on a computer only, not on a frame."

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

$(BUILD)/config.mk: find_libs.sh
	@mkdir -p $(BUILD)
	@CC="$(CC)" ./find_libs.sh $@

$(BUILD)/tests: $(TEST_SRC) $(CORE_SRC) $(HEADERS) $(BUILD)/config.mk Makefile
	$(CC) $(ARCH_FLAGS) -g -O1 $(WARN) $(SANITIZE) $(INC) $(TEST_SRC) $(CORE_SRC) $(LIB_LDLIBS) -lm $(QUIET_LD) -o $@

$(BUILD)/large_photos: large_photos.c samples.c $(CORE_SRC) $(HEADERS) $(BUILD)/config.mk Makefile
	$(CC) $(ARCH_FLAGS) -g -O2 $(WARN) $(INC) large_photos.c samples.c $(CORE_SRC) $(LIB_LDLIBS) -lm $(QUIET_LD) -o $@

clean:
	rm -rf $(BUILD)
