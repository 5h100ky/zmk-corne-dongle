if(CONFIG_SHIELD_DONGLE_SCREEN_169)
  set(DONGLE_SCREEN_SRC ${CMAKE_CURRENT_LIST_DIR}/../dongle_screen/src)

  zephyr_library()
  zephyr_library_sources(${ZEPHYR_BASE}/misc/empty_file.c)
  zephyr_library_include_directories(${ZEPHYR_LVGL_MODULE_DIR})
  zephyr_library_include_directories(${ZEPHYR_BASE}/lib/gui/lvgl/)
  zephyr_library_include_directories(${ZEPHYR_BASE}/drivers)
  zephyr_library_include_directories(${CMAKE_SOURCE_DIR}/include)
  zephyr_library_include_directories(${CMAKE_CURRENT_LIST_DIR}/../dongle_screen/include)
  zephyr_library_include_directories(${DONGLE_SCREEN_SRC})
  zephyr_library_sources(${DONGLE_SCREEN_SRC}/brightness.c)
  zephyr_library_sources(${DONGLE_SCREEN_SRC}/custom_status_screen.c)
  zephyr_library_sources(${DONGLE_SCREEN_SRC}/screen_rotate_init.c)
  zephyr_library_sources(${DONGLE_SCREEN_SRC}/widgets/output_status.c)
  zephyr_library_sources(${DONGLE_SCREEN_SRC}/widgets/battery_status.c)
  zephyr_library_sources(${DONGLE_SCREEN_SRC}/widgets/layer_status.c)
  zephyr_library_sources(${DONGLE_SCREEN_SRC}/widgets/wpm_status.c)
  zephyr_library_sources(${DONGLE_SCREEN_SRC}/widgets/mod_status.c)
  if(CONFIG_DONGLE_SCREEN_APDS9930_DEBUG)
    zephyr_library_sources(${DONGLE_SCREEN_SRC}/widgets/apds9930_status.c)
  endif()
  if(CONFIG_DONGLE_SCREEN_DATETIME_ACTIVE)
    zephyr_library_sources(${DONGLE_SCREEN_SRC}/widgets/datetime_status.c)
    # Detect the build-host UTC offset at compile time (best-effort).
    # On GitHub Actions (UTC) this evaluates to 0, which is fine – the
    # configure the offset separately if local time is required.
    execute_process(
      COMMAND python3 -c
        "import datetime; tz=datetime.datetime.now().astimezone().utcoffset(); print(int(tz.total_seconds()/60) if tz else 0)"
      OUTPUT_VARIABLE _host_utc_offset
      OUTPUT_STRIP_TRAILING_WHITESPACE
      RESULT_VARIABLE _tz_result
    )
    if(NOT _tz_result EQUAL 0 OR _host_utc_offset STREQUAL "")
      set(_host_utc_offset 0)
    endif()
    message(STATUS "Datetime widget: build-host UTC offset = ${_host_utc_offset} min")
    zephyr_library_compile_definitions(
      DONGLE_SCREEN_BUILD_UTC_OFFSET_MINUTES=${_host_utc_offset}
    )
  endif()
  file(GLOB font_sources ${DONGLE_SCREEN_SRC}/fonts/*.c)
  zephyr_library_sources(${font_sources})
endif()
