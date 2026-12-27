# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
file(GLOB DEMO "../src/*.c")
idf_component_register(
	SRCS "main.c" "panel.c" ${DEMO}
	PRIV_REQUIRES esp_app_format esp_driver_i2s esp_lcd esp_mm esp_timer nvs_flash fatfs wear_levelling badge-bsp tpk_crashlog
	INCLUDE_DIRS "."
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-misleading-indentation -Wno-parentheses)
set_source_files_properties("main.c" "panel.c" PROPERTIES COMPILE_OPTIONS "-O2")
set_source_files_properties(${DEMO} PROPERTIES COMPILE_OPTIONS "-O3;-ffast-math;-fno-finite-math-only")
if(TEST)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE TEST=1)
endif()
# The DPI driver has one set of callbacks and the BSP holds it: panel.c keeps the BSP's and adds the refresh
target_link_libraries(${COMPONENT_LIB} INTERFACE
	"-Wl,--wrap=esp_lcd_dpi_panel_register_event_callbacks"
	"-Wl,-u,__wrap_esp_lcd_dpi_panel_register_event_callbacks")
