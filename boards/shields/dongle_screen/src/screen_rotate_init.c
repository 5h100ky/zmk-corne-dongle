#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);
int disp_set_orientation(void)
{
	const struct device *display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	if (!device_is_ready(display))
	{
		LOG_ERR("Display device not ready -- ST7789V driver init failed!");
		return -EIO;
	}

	/*
	 * Do NOT call display_set_orientation() here.
	 *
	 * Physical rotation is encoded entirely in the DTS `mdac` property
	 * and applied by the ST7789V driver at hardware-init time, before
	 * LVGL sets up its rendering pipeline.
	 *
	 * dongle_screen     (280×240 landscape): mdac=0x60  (MX=1, MV=1)
	 * dongle_screen_154 (240×240 portrait):  mdac=0x00  (0° = no rotation)
	 *
	 * In Zephyr 4.x / LVGL v9, display_set_orientation() is intercepted
	 * by Zephyr's LVGL integration layer, which calls lv_display_set_rotation().
	 * Even for DISPLAY_ORIENTATION_NORMAL this triggers a full LVGL display-
	 * state reset: the framebuffer is invalidated and a blank frame is flushed
	 * before ZMK's rendering task has a chance to re-render the widgets,
	 * leaving the screen permanently blank.
	 *
	 * Since mdac handles the rotation at the hardware level, no post-init
	 * orientation call is needed or safe.
	 */

	LOG_INF("Display ready; hardware rotation applied via DTS mdac.");
	return 0;
}

SYS_INIT(disp_set_orientation, APPLICATION, 60);
