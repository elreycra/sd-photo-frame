# The photo core on the frame. On a computer it is built by test/Makefile,
# which takes every file in src/. Here a new file has to be added by name.
idf_component_register(SRCS "src/pf_decode.c" "src/pf_envelope.c" "src/pf_err.c"
                            "src/pf_image.c" "src/pf_json.c" "src/pf_library.c"
                            "src/pf_source.c"
                            "port_esp/pf_crypto_psa.c" "port_esp/pf_fs_fatfs.c"
                       INCLUDE_DIRS "include" "port_esp"
                       REQUIRES fatfs sdmmc
                       PRIV_REQUIRES mbedtls)
