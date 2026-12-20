# The frame apart from its hardware. On a computer it is built by test/Makefile,
# which takes every file in src/. Here a new file has to be added by name.
idf_component_register(SRCS "src/pf_api.c" "src/pf_clock.c" "src/pf_draw.c" "src/pf_font_data.c" "src/pf_frame.c"
                            "src/pf_http.c" "src/pf_mailbox.c" "src/pf_options.c" "src/pf_qr.c" "src/pf_screen.c"
                            "src/pf_thumb.c" "src/pf_time.c" "src/pf_ui.c" "src/pf_update.c" "src/pf_zones.c"
                       INCLUDE_DIRS "include"
                       REQUIRES photo_core
                       PRIV_REQUIRES lwip pthread)
