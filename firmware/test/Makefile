# Tests that run on a computer. From the top of the repo:
#
#   make -C firmware/test          everything, about half a minute
#   make -C firmware/test quick    without the large photos and ESP-IDF's code
#   make -C firmware/test fat-all  many more power cuts, a minute or more
#
# Needs a C compiler, libjpeg-turbo and OpenSSL 3. Node is optional. The power
# cuts on the frame's own code for the card and for settings also need ESP-IDF,
# see ../README.md.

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

# This code comes from ESP-IDF, loaded in this terminal or where the README puts
# it. It is compiled as it is, without our stricter warnings.
IDF := $(or $(IDF_PATH),$(HOME)/esp/esp-idf-v6.0.3)
FATFS := $(IDF)/components/fatfs
FAT_INC := -Ifat/include -isystem $(FATFS)/src -isystem $(FATFS)/diskio
FAT_OBJ := $(BUILD)/fat/ff.o $(BUILD)/fat/ffunicode.o $(BUILD)/fat/ffsystem.o
FAT_SRC := fat/fat_tests.c fat/ram_card.c power_cuts.c samples.c $(CORE)/port_esp/pf_fs_fatfs.c
NVS := $(IDF)/components/nvs_flash
NVS_INC := -Invs/include $(addprefix -isystem $(IDF)/components/,nvs_flash/include nvs_flash/private_include esp_common/include esp_rom/include)
NVS_OBJ := $(patsubst %,$(BUILD)/nvs/%.o,nvs_api nvs_item_hash_list nvs_page nvs_pagemanager nvs_storage nvs_handle_simple \
	nvs_handle_locked nvs_partition nvs_partition_lookup nvs_partition_manager nvs_types nvs_platform esp_rom_crc)
NVS_SRC := nvs/nvs_tests.c $(CORE)/port_esp/pf_store_nvs.c $(CORE)/src/pf_settings.c $(CORE)/src/pf_view.c $(CORE)/src/pf_err.c
vpath %.c $(FATFS)/port/linux $(FATFS)/src $(IDF)/components/esp_rom/linux
vpath %.cpp $(NVS)/src
# Drops what is never called, such as the encrypted storage.
DROP_UNUSED := $(if $(filter Darwin,$(shell uname -s)),-Wl$(comma)-dead_strip,-Wl$(comma)--gc-sections)

.PHONY: all quick vectors large fat fat-all nvs clean
all: quick large fat nvs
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
nvs: $(BUILD)/nvs_tests
	$(BUILD)/nvs_tests
else
SKIPPED := , except the skipped ones
fat fat-all nvs:
	@echo "SKIPPED: power cuts on the frame's own code ($@). ESP-IDF is not in $(IDF)"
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

$(BUILD)/nvs/%.o: %.cpp $(wildcard nvs/include/*.h) $(BUILD)/config.mk Makefile
	@mkdir -p $(BUILD)/nvs
	$(CXX) $(ARCH_FLAGS) -std=gnu++20 -g -O2 -w -DLINUX_TARGET=1 -DNO_DEBUG_STORAGE -ffunction-sections -fsanitize=address -fno-omit-frame-pointer $(NVS_INC) -c $< -o $@

$(BUILD)/nvs/%.o: %.c $(BUILD)/config.mk Makefile
	@mkdir -p $(BUILD)/nvs
	$(CC) $(ARCH_FLAGS) -g -O2 -w $(NVS_INC) -c $< -o $@

$(BUILD)/nvs_tests: $(NVS_SRC) $(NVS_OBJ) $(HEADERS) $(wildcard nvs/include/*.h) $(BUILD)/config.mk Makefile
	$(CC) $(ARCH_FLAGS) -g -O2 $(WARN) $(SANITIZE) -I$(CORE)/port_esp $(NVS_INC) $(INC) $(NVS_SRC) $(NVS_OBJ) -lc++ $(DROP_UNUSED) $(QUIET_LD) -o $@

$(BUILD)/large_photos: large_photos.c samples.c $(CORE_SRC) $(HEADERS) $(BUILD)/config.mk Makefile
	$(CC) $(ARCH_FLAGS) -g -O2 $(WARN) $(INC) large_photos.c samples.c $(CORE_SRC) $(LIB_LDLIBS) -lm $(QUIET_LD) -o $@

clean:
	rm -rf $(BUILD)
