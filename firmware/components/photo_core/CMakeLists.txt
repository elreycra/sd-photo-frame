# The photo core on the frame. On a computer it is built by test/Makefile,
# which takes every file in src/. Here a new file has to be added by name.
idf_component_register(SRCS "src/pf_decode.c" "src/pf_envelope.c" "src/pf_err.c"
                            "src/pf_image.c" "src/pf_json.c" "src/pf_library.c"
                            "src/pf_settings.c" "src/pf_slideshow.c" "src/pf_source.c" "src/pf_view.c"
                            "port_esp/pf_crypto_psa.c" "port_esp/pf_fs_fatfs.c"
                            "port_esp/pf_store_nvs.c"
                       INCLUDE_DIRS "include" "port_esp"
                       REQUIRES fatfs sdmmc nvs_flash
                       PRIV_REQUIRES mbedtls)
