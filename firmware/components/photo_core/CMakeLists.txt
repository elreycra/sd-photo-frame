# The photo core on the frame. On a computer it is built by test/Makefile.
file(GLOB core CONFIGURE_DEPENDS "src/*.c")
idf_component_register(SRCS ${core} "port_esp/pf_crypto_psa.c" "port_esp/pf_fs_fatfs.c"
                       INCLUDE_DIRS "include" "port_esp"
                       REQUIRES fatfs sdmmc
                       PRIV_REQUIRES mbedtls)
