/*
 *
 * FocalTech TouchScreen driver.
 *
 * Copyright (c) 2012-2020, FocalTech Systems, Ltd., all rights reserved.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 */
/*****************************************************************************
 *
 * File Name: focaltech_core.c
 *
 * Author: Focaltech Driver Team
 *
 * Created: 2016-08-08
 *
 * Abstract: entrance for focaltech ts driver
 *
 * Version: V1.0
 *
 *****************************************************************************/

/*****************************************************************************
 * Included header files
 *****************************************************************************/
#include <linux/module.h>
#include <linux/init.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/of_gpio.h>
#include <linux/gpio.h>
#include <linux/of_irq.h>
#include <linux/i2c.h>

#if defined(CONFIG_DRM)
#include <drm/drm_panel.h>
#include <linux/soc/qcom/panel_event_notifier.h>
#elif defined(CONFIG_FB)
#include <linux/notifier.h>
#include <linux/fb.h>
#endif

#include "focaltech_core.h"

#include <linux/power_supply.h>
#include <uapi/linux/sched/types.h>

/*****************************************************************************
 * Private constant and macro definitions using #define
 *****************************************************************************/
#define FTS_DRIVER_PEN_NAME                 "fts_ts,pen"
#define INTERVAL_READ_REG                   200  /* unit:ms */
#define TIMEOUT_READ_REG                    1000 /* unit:ms */
#if FTS_POWER_SOURCE_CUST_EN
#define FTS_VTG_MIN_UV                      2800000
#define FTS_VTG_MAX_UV                      3300000
#define FTS_I2C_VTG_MIN_UV                  1800000
#define FTS_I2C_VTG_MAX_UV                  1800000
#endif
/*****************************************************************************
 * Global variable or extern global variabls/functions
 *****************************************************************************/
struct fts_ts_data *fts_data;

#if FTS_FOD_EN
static int fts_fod_recovery(struct fts_ts_data *ts_data);
#endif

#define FOCALTECH_RX_NUM                    18
#define FOCALTECH_TX_NUM                    39
#define SUPER_RESOLUTION_FACOTR                 100
int touch_mode[Touch_Mode_NUM][VALUE_TYPE_SIZE];

#define HTC_PROJECT_CFG_NAME                    "songyuan_fts_thp_config.ini"


/*****************************************************************************
 * Static function prototypes
 *****************************************************************************/
static int fts_ts_suspend(struct device *dev);
static int fts_ts_resume(struct device *dev);

#ifdef FTS_XIAOMI_TOUCHFEATURE
static int fts_read_palm_data(void);
int fts_read_and_report_foddata(struct fts_ts_data *data);
static void fts_palm_mode_recovery(struct fts_ts_data *ts_data);
static void fts_game_mode_recovery(struct fts_ts_data *ts_data);
static void fts_charger_status_recovery(struct fts_ts_data *ts_data);
static void fts_fod_status_recovery(struct fts_ts_data *ts_data);
static void fts_report_rate_recovery(struct fts_ts_data *ts_data);
static void fts_game_idle_high_refresh_recovery(struct fts_ts_data *ts_data);
static void fts_recover_gesture_from_sleep(struct fts_ts_data *data);
static void fts_update_gesture_state(struct fts_ts_data *ts_data, u8 value);
static void fts_update_touchmode_data(struct fts_ts_data *ts_data);
static int fts_switch_report_rate(struct fts_ts_data *ts_data, bool on);
#ifdef CONFIG_FACTORY_BUILD
static int fts_fac_dt2w_test(int value);
#endif

#define ORIENTATION_0_OR_180                    0 /* anticlockwise 0 or 180 degrees */
#define NORMAL_ORIENTATION_90                   1 /* anticlockwise 90 degrees in normal */
#define NORMAL_ORIENTATION_270                  2 /* anticlockwise 270 degrees in normal */
#define GAME_ORIENTATION_90                 3 /* anticlockwise 90 degrees in game */
#define GAME_ORIENTATION_270                    4 /* anticlockwise 270 degrees in game */
#endif

#ifdef CRC_CHECK

#if defined(SOC_LITTLE_ENDIAN) && SOC_LITTLE_ENDIAN
/* static u32 buf_len[37] = {1,1,2,4,4,4,4,1,1,1,1,1,1,2,2,2,2,2,2,2,4,2,2,1,1,2,2,1,1,1,2,1,2,2,((ROW_NUM_MAX + 2) * COL_NUM_MAX * 2 + 4 * (ROW_NUM_MAX + COL_NUM_MAX + 2)),24,24}; */
static u32 buf_len[91] = {1, 1, 2, 4, 4, 4, 4, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 2, 2, ((ROW_NUM_MAX + 2) * COL_NUM_MAX * 2 + 4 * (ROW_NUM_MAX + COL_NUM_MAX + 2)), \
                          1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
                         };
#endif

#define CRC32_POLYNOMIAL                    0xE89061DB

#endif

#define TPDEBUG_IN_D 1
#ifndef TPDEBUG_IN_D
static struct proc_dir_entry *touch_debug;
#endif /* TPDEBUG_IN_D */

static int htc_ic_mode = 0;
enum FTS_LOG_LEVEL debug_log_level = FTS_LOG_INFO;

void fts_msleep(unsigned long msecs)
{
    if (msecs > 20) {
        msleep(msecs);
    } else if (msecs > 0) {
        usleep_range(msecs * 1000, (msecs + 2) * 1000);
    }
}

int fts_check_cid(struct fts_ts_data *ts_data, u8 id_h)
{
    int i = 0;
    struct ft_chip_id_t *cid = &ts_data->ic_info.cid;
    u8 cid_h = 0x0;

    if (cid->type == 0)
        return -ENODATA;

    for (i = 0; i < FTS_MAX_CHIP_IDS; i++) {
        cid_h = ((cid->chip_ids[i] >> 8) & 0x00FF);
        if (cid_h && (id_h == cid_h)) {
            return 0;
        }
    }

    return -ENODATA;
}

int set_screen_off_gestrue_failure_debug_mode(struct fts_ts_data *ts_data, u8 debug_mode)
{
    int ret = 0;

    ret = fts_write_reg(0xE7, debug_mode);
    if (ret < 0) {
        FTS_ERROR("write regE7=0x%x fail,ret=%d\n", debug_mode, ret);
    }
    ts_data->debug_mode = debug_mode;
    return ret;
}


int get_screen_off_gestrue_failure_debug_info(struct fts_ts_data *ts_data,
        u8 *data, size_t data_len)
{
    int ret = 0;
    u8 *read_buf;
    int read_len = 0;
    u8 cmd = 0;

    if (!data) {
        FTS_ERROR("data in NULL");
        return -ENODATA;
    }

    read_buf = (u8 *)kzalloc(2056, GFP_KERNEL);
    if (!read_buf) {
        FTS_ERROR("read_buf zalloc fail");
        return -ENODATA;
    }

#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    mutex_lock(&ts_data->debug_mutex);
#endif
    switch (ts_data->debug_mode) {
    case DEBUG_MODE0:
    case DEBUG_MODE1:
        cmd = 0xE1;
        read_len = FTS_GES_DEBUG_MODE01_LEN;
        ret = fts_read(&cmd, 1, read_buf, read_len);
        if (ret < 0) {
            FTS_ERROR("read regE1 fail,ret=%d\n", ret);
        }
        if (read_len > data_len) {
            FTS_ERROR("debug buffer too small, need=%d, size=%zu\n",
                    read_len, data_len);
            ret = -EINVAL;
            break;
        }
        memcpy(data, read_buf, read_len);
        break;

    case DEBUG_MODE2:
        cmd = 0xE8;
        read_len = FTS_GES_DEBUG_MODE2_LEN;
        ret = fts_read(&cmd, 1, read_buf, read_len);
        if (ret < 0) {
            FTS_ERROR("read regE8 fail,ret=%d\n", ret);
        }
        if (read_len > data_len) {
            FTS_ERROR("debug buffer too small, need=%d, size=%zu\n",
                    read_len, data_len);
            ret = -EINVAL;
            break;
        }
        memcpy(data, read_buf, read_len);
        break;

    case DEBUG_MODE3:
        cmd = 0xE8;
        read_len = FTS_GES_DEBUG_MODE3_LEN;
        ret = fts_read(&cmd, 1, read_buf, read_len);
        if (ret < 0) {
            FTS_ERROR("read regE8 fail,ret=%d\n", ret);
        }
        if (read_len > data_len) {
            FTS_ERROR("debug buffer too small, need=%d, size=%zu\n",
                    read_len, data_len);
            ret = -EINVAL;
            break;
        }
        memcpy(data, read_buf, read_len);
        break;

    default:
        FTS_ERROR("No corresponding debug mode obtained. Please set it.\n");
        break;

    }
#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    mutex_unlock(&ts_data->debug_mutex);
#endif

    if (read_buf) {
        kfree(read_buf);
        read_buf = NULL;
    }
    return ret;
}

#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
static int fts_gesture_debug_cmd_mode(u8 debug_mode)
{
    switch (debug_mode) {
    case 0:
        return 0;
    case DEBUG_MODE0:
        return 1;
    case DEBUG_MODE1:
        return 2;
    case DEBUG_MODE2:
        return 3;
    case DEBUG_MODE3:
        return 4;
    default:
        return -1;
    }
}

static const char *fts_gesture_debug_reg_name(u8 debug_mode)
{
    switch (debug_mode) {
    case DEBUG_MODE0:
    case DEBUG_MODE1:
        return "E1";
    case DEBUG_MODE2:
    case DEBUG_MODE3:
        return "E8";
    default:
        return "NA";
    }
}

static const char *fts_gesture_debug_mode_name(u8 debug_mode)
{
    switch (debug_mode) {
    case 0:
        return "OFF";
    case DEBUG_MODE0:
        return "DEBUG_MODE0";
    case DEBUG_MODE1:
        return "DEBUG_MODE1";
    case DEBUG_MODE2:
        return "DEBUG_MODE2";
    case DEBUG_MODE3:
        return "DEBUG_MODE3";
    default:
        return "UNKNOWN";
    }
}

/* Print arbitrarily-long touch buffers at FTS_INFO level.
 * The kernel's single printk line is limited to ~1024 chars, so split the
 * dump into multiple FTS_INFO calls when datalen exceeds that budget.
 */
static void fts_show_touch_buffer_info(u8 *data, u32 datalen)
{
    u32 i = 0;
    u32 count = 0;
    u32 chunk_start = 0;
    u32 chunk_count = 0;
    char *tmpbuf = NULL;

    if (!data || !datalen)
        return;

    tmpbuf = kzalloc(1024, GFP_KERNEL);
    if (!tmpbuf) {
        FTS_ERROR("tmpbuf zalloc fail");
        return;
    }

    for (i = 0; i < datalen; i++) {
        if (chunk_count >= 300) {
            FTS_INFO("touch_buf[%u-%u]:%s", chunk_start, i - 1, tmpbuf);
            count = 0;
            chunk_count = 0;
            tmpbuf[0] = '\0';
            chunk_start = i;
        }
        count += snprintf(tmpbuf + count, 1024 - count, "%02X,", data[i]);
        chunk_count++;
    }
    if (count > 0)
        FTS_INFO("touch_buf[%u-%u]:%s", chunk_start, datalen - 1, tmpbuf);

    kfree(tmpbuf);
}

/* Volume-key trigger sequence for DEBUG_MODE3 (mode 4) one-shot dump:
 *   ENTER: vol+/-/+/-  (UP, DOWN, UP, DOWN)
 * Adjacent keys must occur within FTS_GES_DEBUG_VOLKEY_TIMEOUT_MS.
 */
static const unsigned int fts_volkey_enter_seq[FTS_GES_DEBUG_VOLKEY_SEQ_LEN] = {
    KEY_VOLUMEUP, KEY_VOLUMEDOWN, KEY_VOLUMEUP, KEY_VOLUMEDOWN,
};

/* Process-context worker for vol-key triggered mode change.
 * The input_handler->event callback runs in atomic/IRQ context (the input
 * core holds a spinlock while dispatching), so the sleeping bus writes in
 * set_screen_off_gestrue_failure_debug_mode() must be deferred here.
 * Also dumps the MODE3 buffer right after entering MODE3 so the captured
 * debug data is visible in the kernel log without any extra trigger.
 */
static void fts_volkey_work_func(struct work_struct *work)
{
    struct fts_ts_data *ts_data = container_of(work, struct fts_ts_data,
                                               volkey_work);
    u8 target = ts_data->volkey_target_mode;
    u8 restore_mode = ts_data->debug_mode;
    u8 *debug_buf;
    int ret = 0;

    if (!ts_data->suspended)
        return;

    if (target != DEBUG_MODE3)
        return;

    FTS_INFO("gesture_debug: trigger=volkey, action=enter, user_mode=%d, e7_mode=0x%02x(%s), restore_e7_mode=0x%02x(%s)",
             fts_gesture_debug_cmd_mode(DEBUG_MODE3), DEBUG_MODE3,
             fts_gesture_debug_mode_name(DEBUG_MODE3), restore_mode,
             fts_gesture_debug_mode_name(restore_mode));
    set_screen_off_gestrue_failure_debug_mode(ts_data, DEBUG_MODE3);
    debug_buf = kzalloc(FTS_GES_DEBUG_MODE3_LEN, GFP_KERNEL);
    if (debug_buf) {
        msleep(FTS_GES_DEBUG_SWITCH_DELAY_MS);
        ret = get_screen_off_gestrue_failure_debug_info(ts_data, debug_buf,
            FTS_GES_DEBUG_MODE3_LEN);
        FTS_INFO("gesture_debug: trigger=volkey, user_mode=%d, e7_mode=0x%02x(%s), read_reg=%s, read_len=%d, ret=%d",
                 fts_gesture_debug_cmd_mode(DEBUG_MODE3), DEBUG_MODE3,
                 fts_gesture_debug_mode_name(DEBUG_MODE3),
                 fts_gesture_debug_reg_name(DEBUG_MODE3), FTS_GES_DEBUG_MODE3_LEN, ret);
        fts_show_touch_buffer_info(debug_buf, FTS_GES_DEBUG_MODE3_LEN);
        kfree(debug_buf);
    } else {
        FTS_ERROR("gesture_debug: trigger=volkey, action=alloc_fail, user_mode=%d, e7_mode=0x%02x(%s), read_len=%d",
                  fts_gesture_debug_cmd_mode(DEBUG_MODE3), DEBUG_MODE3,
                  fts_gesture_debug_mode_name(DEBUG_MODE3), FTS_GES_DEBUG_MODE3_LEN);
    }

    FTS_INFO("gesture_debug: trigger=volkey, action=restore, user_mode=%d, e7_mode=0x%02x(%s)",
             fts_gesture_debug_cmd_mode(restore_mode), restore_mode,
             fts_gesture_debug_mode_name(restore_mode));
    set_screen_off_gestrue_failure_debug_mode(ts_data, restore_mode);
    if ((restore_mode & DEBUG_MODE2) && ts_data->suspended &&
        !ts_data->gesture_debug_thread_running) {
        ts_data->gesture_debug_thread_running = true;
        schedule_delayed_work(&ts_data->gesture_debug_work,
            msecs_to_jiffies(ts_data->gesture_debug_interval_ms));
    }
}

static void fts_gesture_debug_volkey_feed(struct fts_ts_data *ts_data, unsigned int keycode)
{
    unsigned long now = jiffies;
    bool match_enter;
    int idx;

    if (!ts_data)
        return;

    /* Reset state machine if interval exceeded. */
    if (ts_data->volkey_seq_idx > 0 &&
        time_after(now, ts_data->volkey_last_jiffies +
                   msecs_to_jiffies(FTS_GES_DEBUG_VOLKEY_TIMEOUT_MS))) {
        ts_data->volkey_seq_idx = 0;
    }

    idx = ts_data->volkey_seq_idx;
    match_enter = (keycode == fts_volkey_enter_seq[idx]);

    if (!match_enter) {
        /* Try restart from position 0 with current key. */
        ts_data->volkey_seq_idx = 0;
        if (keycode == fts_volkey_enter_seq[0]) {
            ts_data->volkey_seq_idx = 1;
            ts_data->volkey_last_jiffies = now;
        }
        return;
    }

    ts_data->volkey_seq_idx++;
    ts_data->volkey_last_jiffies = now;

    if (ts_data->volkey_seq_idx >= FTS_GES_DEBUG_VOLKEY_SEQ_LEN) {
        ts_data->volkey_seq_idx = 0;
        /* Called from input_handler->event (atomic); defer the bus I/O. */
        FTS_INFO("volkey ENTER seq matched, schedule DEBUG_MODE3(mode 4) dump");
        ts_data->volkey_target_mode = DEBUG_MODE3;
        schedule_work(&ts_data->volkey_work);
    }
}

static void fts_volkey_input_event(struct input_handle *handle,
                                   unsigned int type, unsigned int code,
                                   int value)
{
    struct fts_ts_data *ts_data = fts_data;

    if (type != EV_KEY || value != 1)
        return;
    if (code != KEY_VOLUMEUP && code != KEY_VOLUMEDOWN)
        return;
    if (!ts_data || !ts_data->suspended)
        return;

    fts_gesture_debug_volkey_feed(ts_data, code);
}

static int fts_volkey_input_connect(struct input_handler *handler,
                                    struct input_dev *dev,
                                    const struct input_device_id *id)
{
    struct input_handle *handle;
    int error;

    handle = kzalloc(sizeof(*handle), GFP_KERNEL);
    if (!handle)
        return -ENOMEM;

    handle->dev = dev;
    handle->handler = handler;
    handle->name = "fts_volkey_handle";

    error = input_register_handle(handle);
    if (error)
        goto err_free;

    error = input_open_device(handle);
    if (error)
        goto err_unreg;

    return 0;

err_unreg:
    input_unregister_handle(handle);
err_free:
    kfree(handle);
    return error;
}

static void fts_volkey_input_disconnect(struct input_handle *handle)
{
    input_close_device(handle);
    input_unregister_handle(handle);
    kfree(handle);
}

static bool fts_volkey_match(struct input_handler *handler,
                             struct input_dev *dev)
{
    /* Only bind to devices that report both EV_KEY and one of the volume keys. */
    if (!test_bit(EV_KEY, dev->evbit))
        return false;
    if (!test_bit(KEY_VOLUMEUP, dev->keybit) &&
        !test_bit(KEY_VOLUMEDOWN, dev->keybit))
        return false;
    return true;
}

static const struct input_device_id fts_volkey_ids[] = {
    {
        .flags = INPUT_DEVICE_ID_MATCH_EVBIT,
        .evbit = { BIT_MASK(EV_KEY) },
    },
    { },
};

static int fts_volkey_handler_register(struct fts_ts_data *ts_data)
{
    int ret;

    if (ts_data->volkey_handler_registered)
        return 0;

    memset(&ts_data->volkey_handler, 0, sizeof(ts_data->volkey_handler));
    ts_data->volkey_handler.event      = fts_volkey_input_event;
    ts_data->volkey_handler.connect    = fts_volkey_input_connect;
    ts_data->volkey_handler.disconnect = fts_volkey_input_disconnect;
    ts_data->volkey_handler.match      = fts_volkey_match;
    ts_data->volkey_handler.name       = "fts_volkey";
    ts_data->volkey_handler.id_table   = fts_volkey_ids;

    ret = input_register_handler(&ts_data->volkey_handler);
    if (ret < 0) {
        FTS_ERROR("register volkey input_handler fail,ret=%d", ret);
        return ret;
    }
    ts_data->volkey_handler_registered = true;
    FTS_INFO("volkey input_handler registered");
    return 0;
}

static void fts_volkey_handler_unregister(struct fts_ts_data *ts_data)
{
    if (!ts_data->volkey_handler_registered)
        return;
    input_unregister_handler(&ts_data->volkey_handler);
    ts_data->volkey_handler_registered = false;
}
#endif /* FOCAL_GESTURE_DEBUG_SUPPORT */

static int ft3685g_check_reset(void)
{
    int i = 0;
    int ret = 0;
    u8 value = 0;

    ret = fts_reset_proc_for_test(50);
    if (ret < 0) {
        FTS_ERROR("reset fail,ret=%d\n", ret);
        return -EIO;
    }

    for (i = 0; i < 3; i++) {
        ret = fts_read_reg(0x9f, &value);
        if (ret < 0) {
            FTS_ERROR("read reg9f fail,ret=%d\n", ret);
        }
        FTS_INFO("read reg9f=%x", value);
        if ((value == 0x58) || (value == 0x83)) {
            return 0;
        }
        fts_msleep(50);
    }
    return -EIO;
}

static bool ft3685g_rst_test(void)
{
    u8 value_1 = 0;
    u8 value_2 = 0;
    u8 value_3 = 0;
    int ret = 0;
    bool tmp_result = false;

    ret = fts_read_reg(0xad, &value_1);
    if (ret < 0) {
        FTS_ERROR("value_1 read reg 0xad fail,ret=%d\n", ret);
        goto out;
    }

    ret = fts_write_reg(0xad, (value_1 + 1));
    if (ret < 0) {
        FTS_ERROR("write reg 0xad fail,ret=%d\n", ret);
        goto restore_reg;
    }

    fts_msleep(10);
    ret = fts_read_reg(0xad, &value_2);
    if (ret < 0) {
        FTS_ERROR("value_2 read reg 0xad fail,ret=%d\n", ret);
        goto restore_reg;
    }

    FTS_INFO("value_1=%x,value_2=%x\n", value_1, value_2);
    if (value_2 != (value_1 + 1)) {
        FTS_ERROR("regad: read(%d)!=write(%d)", value_2, (value_1 + 1));
        goto restore_reg;
    }

    ret = ft3685g_check_reset();
    if (ret < 0) {
        FTS_ERROR("check reset failed,ret=%d\n", ret);
        goto restore_reg;
    }

    ret = fts_read_reg(0xad, &value_3);
    if (ret < 0) {
        FTS_ERROR("after read reg 0xad fail,ret=%d\n", ret);
        goto restore_reg;
    }

    FTS_INFO("value_1=%x,value_3=%x\n", value_1, value_3);
    if (value_1 == value_3) {
        tmp_result = true;
    } else {
        tmp_result = false;
        FTS_ERROR("value_befor=%x,value_after=%x\n", value_1, value_3);
    }
restore_reg:
    fts_write_reg(0xad, value_1);
out:
    return !!tmp_result;
}


#ifdef CRC_CHECK
int32_t thp_crc32_check(char *s32_message, int s32_len)
{
    int i;
    // int j;
    int k;
    int s32_remainder;
    unsigned char u8_byteData;
    s32_remainder = 0UL;

    for (i = 0; i < s32_len; i++) {
        u8_byteData = s32_message[i] ;//>> (j * 8);
        s32_remainder ^= (u8_byteData << 24);
        for (k = 8; k > 0; --k) {
            //Try to divide the current data bit
            if (s32_remainder & (1UL << 31)) {
                s32_remainder = (s32_remainder << 1) ^ CRC32_POLYNOMIAL;
            } else {
                s32_remainder = (s32_remainder << 1);
            }
        }
    }
    return s32_remainder;
}

static int32_t tp_thp_crc32_check_int(int s32_message[], int s32_len)
{
    int i;
    int j;
    int k;
    int s32_remainder;
    unsigned char u8_byteData;
    s32_remainder = 0UL;
    for (i = 0; i < s32_len; i++) {
        for (j = 3; j >= 0; j--) {
            // Get the correct byte ordering
            u8_byteData = s32_message[i] >> (j * 8);
            // Bring the next byte into the remainder
            s32_remainder ^= (u8_byteData << 24);
            // Perform modulo-2 division, a bit at a time
            for (k = 8; k > 0; --k) {
                // Try to divide the current data bit
                if (s32_remainder & (1UL << 31)) {
                    s32_remainder = (s32_remainder << 1) ^ CRC32_POLYNOMIAL;
                } else {
                    s32_remainder = (s32_remainder << 1);
                }
            }
        }
    }
    return s32_remainder;
}

static bool fts_frame_parse_data(struct fts_ts_data *ts_data, struct frame_afe_data *thp_data, bool crc_result)
{
    int last_ap_crc = 0;

    if (!thp_data) {
        FTS_ERROR("touch data NULL");
        return TOUCH_ERROR;
    }

    ts_data->frame_data.protocol_type = thp_data->protocol_type;
    ts_data->frame_data.protocol_version = thp_data->protocol_version;
    ts_data->frame_data.head_cnt = thp_data->head_cnt;
    ts_data->frame_data.crc = thp_data->crc;
    ts_data->frame_data.crc_len = thp_data->crc_len;
    ts_data->frame_data.n_crc = thp_data->n_crc;
    ts_data->frame_data.n_crc_len = thp_data->n_crc_len;
    ts_data->frame_data.scan_saturation_state = thp_data->scan_saturation_state;
    ts_data->frame_data.data_type = thp_data->data_type;
    ts_data->frame_data.event_info = thp_data->event_info;
    ts_data->frame_data.noise_lvl = thp_data->noise_lvl;
    ts_data->frame_data.scan_mode = thp_data->scan_mode;
    ts_data->frame_data.scan_rate = thp_data->scan_rate;
    ts_data->frame_data.scan_freq = thp_data->scan_freq;
    ts_data->frame_data.frame_no = thp_data->frame_no;
    ts_data->frame_data.drop_frame_no = thp_data->drop_frame_no;
    ts_data->frame_data.noise_r0 = thp_data->noise_r0;
    ts_data->frame_data.noise_r1 = thp_data->noise_r1;
    ts_data->frame_data.noise_r2 = thp_data->noise_r2;
    ts_data->frame_data.noise_r3 = thp_data->noise_r3;
    ts_data->frame_data.noise_r4 = thp_data->noise_r4;
    ts_data->frame_data.noise_r5 = thp_data->noise_r5;
    //alignment int
    if ((thp_data->cur_frame_len % 4) != 0) {
        ts_data->frame_data.cur_frame_len = thp_data->cur_frame_len + 4 - (thp_data->cur_frame_len % 4);
    }
    ts_data->frame_data.next_frame_len = thp_data->next_frame_len;
    ts_data->frame_data.numCol = thp_data->numCol;
    ts_data->frame_data.numRow = thp_data->numRow;
    ts_data->frame_data.ic_ms_time = thp_data->ic_ms_time;
    ts_data->frame_data.reserved_scan_rate = thp_data->reserved_scan_rate;
    ts_data->frame_data.reserved_scan_freq = thp_data->reserved_scan_freq;
    ts_data->frame_data.write_cmd_cnt = thp_data->write_cmd_cnt;
    ts_data->frame_data.frame_data_type = thp_data->frame_data_type;
    ts_data->frame_data.flg_buf_low = thp_data->flg_buf_low;
    ts_data->frame_data.flg_buf_high = thp_data->flg_buf_high;
    ts_data->frame_data.debug_buf_size = thp_data->debug_buf_size;
    ts_data->frame_data.reserved_big_buf_size = thp_data->reserved_big_buf_size;
    ts_data->frame_data.write_cmd = thp_data->write_cmd;

    memcpy(ts_data->frame_data.mc_data, thp_data->mc_data, (TX_NUM * RX_NUM * 2));
    memcpy(ts_data->frame_data.scap_raw, thp_data->scap_raw, ((TX_NUM + RX_NUM) * 2));
    memcpy(ts_data->frame_data.scap2_raw, thp_data->scap2_raw, ((TX_NUM + RX_NUM) * 2));
    memcpy(ts_data->frame_data.debug_buf, thp_data->debug_buf, DEBUG_BUF_SIZE);
    memcpy(ts_data->frame_data.reserved_big_buf, thp_data->reserved_big_buf, RESERVES_BIG_BUF_SIZE);

    // fts bug
    // crc_result = true;
    if (crc_result) {
        /* ts_data->frame_data.crc = thp_crc32_check(&ts_data->frame_data.scan_saturation_state, (sizeof(struct frame_thp_data) - 20));
        FTS_INFO("length: %d", (sizeof(struct frame_thp_data))); */
        /* crc result for thp check */
        last_ap_crc = tp_thp_crc32_check_int(&((int *)(&(ts_data->frame_data)))[5], (sizeof(struct frame_thp_data)) / 4 - 5);
        ts_data->frame_data.crc = last_ap_crc;
        ts_data->frame_data.n_crc = ~ts_data->frame_data.crc;
        // for crc debug
        // FTS_ERROR("length of frame_thp_data: %lu, frame_data.crc: %d, frame_data.n_crc: %d tp_raw %p", (sizeof(struct frame_thp_data)),ts_data->frame_data.crc,ts_data->frame_data.n_crc, &(ts_data->frame_data));
    }

    return 0;
}
#endif

/*****************************************************************************
 * Name: fts_wait_tp_to_valid
 * Brief: Read chip id until TP FW become valid(Timeout: TIMEOUT_READ_REG),
 *        need call when reset/power on/resume...
 * Input:
 * Output:
 * Return: return 0 if tp valid, otherwise return error code
 *****************************************************************************/
int fts_wait_tp_to_valid(void)
{
    int ret = 0;
    int cnt = 0;
    u8 idh = 0;
    struct fts_ts_data *ts_data = fts_data;
    u8 chip_idh = ts_data->ic_info.ids.chip_idh;

    do {
        ret = fts_read_reg(FTS_REG_CHIP_ID, &idh);
        if ((idh == chip_idh) || (fts_check_cid(ts_data, idh) == 0)) {
            FTS_INFO("TP Ready,Device ID:0x%02x", idh);
            return 0;
        } else
            FTS_DEBUG("TP Not Ready,ReadData:0x%02x,ret:%d", idh, ret);

        cnt++;
        msleep(INTERVAL_READ_REG);
    } while ((cnt * INTERVAL_READ_REG) < TIMEOUT_READ_REG);

    return -EIO;
}

/*****************************************************************************
 * Name: fts_tp_state_recovery
 * Brief: Need execute this function when reset
 * Input:
 * Output:
 * Return:
 *****************************************************************************/
void fts_tp_state_recovery(struct fts_ts_data *ts_data)
{
    FTS_VERBOSE("Enter");
    /* wait tp stable */
    fts_wait_tp_to_valid();
    /* recover TP charger state 0x8B */
    fts_charger_status_recovery(ts_data);
    /* recover TP cover state 0xC1 */
    /* fts_ex_mode_recovery(ts_data); */
#if FTS_FOD_EN
    fts_fod_recovery(ts_data);
#endif
    /* recover TP gesture state 0xD0 */
    fts_gesture_recovery(ts_data);
    /* recover TP report_rate state 0x92 */
    fts_report_rate_recovery(ts_data);
#ifdef FTS_XIAOMI_TOUCHFEATURE
    /* recover TP game mode state */
    fts_game_mode_recovery(ts_data);
    /* recover TP idle refresh state 0x8E */
    fts_game_idle_high_refresh_recovery(ts_data);
    /* recover TP palm mode state */
    fts_palm_mode_recovery(ts_data);
    /* recover TP fod state 0xCF */
    fts_fod_status_recovery(ts_data);
#endif
    FTS_VERBOSE("Exit");
}

int fts_reset_proc(int hdelayms)
{
    FTS_INFO("tp reset in");
    gpio_direction_output(fts_data->pdata->reset_gpio, 0);
    msleep(1);
    gpio_direction_output(fts_data->pdata->reset_gpio, 1);
    if (hdelayms)
        msleep(hdelayms);
    return 0;
}

int fts_reset_proc_for_test(int hdelayms)
{
    FTS_INFO("tp reset in");
    gpio_direction_output(fts_data->pdata->reset_gpio, 0);
    msleep(1);

    gpio_direction_output(fts_data->pdata->reset_gpio, 1);
    if (hdelayms)
        msleep(hdelayms);
    return 0;
}

int fts_recover_after_reset(void)
{
    int i = 0;
    u8 id = 0;
    s32 value = 135;

    for (i = 0; i < 20; i++) {
        // read chip id (hight 8 digits)
        fts_read_reg(FTS_REG_CHIP_ID, &id);
        if (id == 0x58) { /* n11a: 0x56, n12/a: 0x36, songyuan: 0x58*/
            break;
        }
        msleep(10);
    }
    if (i >= 20) {
        FTS_ERROR("wait tp fw valid timeout");
    }

#ifdef FTS_TOUCHSCREEN_FOD
    if (fts_data->gesture_status & GESTURE_LONGPRESS_EVENT) {
        FTS_INFO("restore CF bit1(FOD) after reset");
        fts_fod_reg_write(FTS_REG_GESTURE_FOD_ON, true);
    }
#endif

    if (fts_data->report_rate_status == 135) {
        FTS_INFO("report_rate = %d\n", fts_data->report_rate_status);
        /* reset Report_Rate to 135HZ */
        if (fts_thp_ic_write_interfaces(SET_REPORT_RATE_TYPE, &value, 2) < 0) {
            FTS_ERROR("Failed to switch Report_Rate to 135HZ");
        }
    }
    return 0;
}

void fts_irq_disable(void)
{
    unsigned long irqflags;

    FTS_INFO("Enter");
    spin_lock_irqsave(&fts_data->irq_lock, irqflags);

    if (!fts_data->irq_disabled) {
        disable_irq_nosync(fts_data->irq);
        fts_data->irq_disabled = true;
    }

    spin_unlock_irqrestore(&fts_data->irq_lock, irqflags);

}

void fts_irq_enable(void)
{
    unsigned long irqflags = 0;

    FTS_INFO("Enter");
    spin_lock_irqsave(&fts_data->irq_lock, irqflags);

    if (fts_data->irq_disabled) {
        enable_irq(fts_data->irq);
        fts_data->irq_disabled = false;
    }

    spin_unlock_irqrestore(&fts_data->irq_lock, irqflags);
}

void fts_hid2std(void)
{
    int ret = 0;
    u8 buf[3] = {0xEB, 0xAA, 0x09};

    if (fts_data->bus_type != BUS_TYPE_I2C)
        return;

    ret = fts_write(buf, 3);
    if (ret < 0) {
        FTS_ERROR("hid2std cmd write fail");
    } else {
        msleep(10);
        buf[0] = buf[1] = buf[2] = 0;
        ret = fts_read(NULL, 0, buf, 3);
        if (ret < 0) {
            FTS_ERROR("hid2std cmd read fail");
        } else if ((buf[0] == 0xEB) && (buf[1] == 0xAA) && (buf[2] == 0x08)) {
            FTS_DEBUG("hidi2c change to stdi2c successful");
        } else {
            FTS_DEBUG("hidi2c change to stdi2c not support or fail");
        }
    }
}

static void fts_recover_gesture_from_sleep(struct fts_ts_data *data)
{
    FTS_INFO("Enter");
    fts_reset_proc(50);
    fts_tp_state_recovery(data);
    fts_irq_enable();
    if (!data->irq_wake) {
        if (enable_irq_wake(data->irq))
            FTS_ERROR("enable_irq_wake(irq:%d) fail", data->irq);
        data->irq_wake = true;
    }
    FTS_INFO("Exit");
}

static int fts_match_cid(struct fts_ts_data *ts_data,
                         u16 type, u8 id_h, u8 id_l, bool force)
{
#ifdef FTS_CHIP_ID_MAPPING
    u32 i = 0;
    u32 j = 0;
    struct ft_chip_id_t chip_id_list[] = FTS_CHIP_ID_MAPPING;
    u32 cid_entries = sizeof(chip_id_list) / sizeof(struct ft_chip_id_t);
    u16 id = (id_h << 8) + id_l;

    memset(&ts_data->ic_info.cid, 0, sizeof(struct ft_chip_id_t));
    for (i = 0; i < cid_entries; i++) {
        if (!force && (type == chip_id_list[i].type)) {
            break;
        } else if (force && (type == chip_id_list[i].type)) {
            FTS_INFO("match cid,type:0x%x", (int)chip_id_list[i].type);
            ts_data->ic_info.cid = chip_id_list[i];
            return 0;
        }
    }

    if (i >= cid_entries) {
        return -ENODATA;
    }

    for (j = 0; j < FTS_MAX_CHIP_IDS; j++) {
        if (id == chip_id_list[i].chip_ids[j]) {
            FTS_DEBUG("cid:%x==%x", id, chip_id_list[i].chip_ids[j]);
            FTS_INFO("match cid,type:0x%x", (int)chip_id_list[i].type);
            ts_data->ic_info.cid = chip_id_list[i];
            return 0;
        }
    }

    return -ENODATA;
#else
    return -EINVAL;
#endif
}


static int fts_get_chip_types(
    struct fts_ts_data *ts_data,
    u8 id_h, u8 id_l, bool fw_valid)
{
    u32 i = 0;
    struct ft_chip_t ctype[] = FTS_CHIP_TYPE_MAPPING;
    u32 ctype_entries = sizeof(ctype) / sizeof(struct ft_chip_t);

    if ((id_h == 0x0) || (id_l == 0x0)) {
        FTS_ERROR("id_h/id_l is 0");
        return -EINVAL;
    }

    FTS_INFO("verify id:0x%02x%02x", id_h, id_l);
    for (i = 0; i < ctype_entries; i++) {
        if (fw_valid == VALID) {
            if (((id_h == ctype[i].chip_idh) && (id_l == ctype[i].chip_idl))
                || (!fts_match_cid(ts_data, ctype[i].type, id_h, id_l, 0)))
                break;
        } else {
            if (((id_h == ctype[i].rom_idh) && (id_l == ctype[i].rom_idl))
                || ((id_h == ctype[i].pb_idh) && (id_l == ctype[i].pb_idl))
                || ((id_h == ctype[i].bl_idh) && (id_l == ctype[i].bl_idl))) {
                break;
            }
        }
    }

    if (i >= ctype_entries) {
        return -ENODATA;
    }

    fts_match_cid(ts_data, ctype[i].type, id_h, id_l, 1);
    ts_data->ic_info.ids = ctype[i];
    return 0;
}

static int fts_read_bootid(struct fts_ts_data *ts_data, u8 *id)
{
    int ret = 0;
    u8 chip_id[2] = { 0 };
    u8 id_cmd[4] = { 0 };
    u32 id_cmd_len = 0;

    id_cmd[0] = FTS_CMD_START1;
    id_cmd[1] = FTS_CMD_START2;
    ret = fts_write(id_cmd, 2);
    if (ret < 0) {
        FTS_ERROR("start cmd write fail");
        return ret;
    }

    msleep(FTS_CMD_START_DELAY);
    id_cmd[0] = FTS_CMD_READ_ID;
    id_cmd[1] = id_cmd[2] = id_cmd[3] = 0x00;
    if (ts_data->ic_info.is_incell)
        id_cmd_len = FTS_CMD_READ_ID_LEN_INCELL;
    else
        id_cmd_len = FTS_CMD_READ_ID_LEN;
    ret = fts_read(id_cmd, id_cmd_len, chip_id, 2);
    if ((ret < 0) || (chip_id[0] == 0x0) || (chip_id[1] == 0x0)) {
        FTS_ERROR("read boot id fail,read:0x%02x%02x", chip_id[0], chip_id[1]);
        return -EIO;
    }

    id[0] = chip_id[0];
    id[1] = chip_id[1];
    return 0;
}

/*****************************************************************************
 * Name: fts_get_ic_information
 * Brief: read chip id to get ic information, after run the function, driver w-
 *        ill know which IC is it.
 *        If cant get the ic information, maybe not focaltech's touch IC, need
 *        unregister the driver
 * Input:
 * Output:
 * Return: return 0 if get correct ic information, otherwise return error code
 *****************************************************************************/
static int fts_get_ic_information(struct fts_ts_data *ts_data)
{
    int ret = 0;
    int cnt = 0;
    u8 chip_id[2] = { 0 };

    ts_data->ic_info.is_incell = FTS_CHIP_IDC;
    ts_data->ic_info.hid_supported = FTS_HID_SUPPORTTED;


    for (cnt = 0; cnt < FTS_MAX_RETRIES_READ_BOOTID; cnt++) {
        fts_reset_proc(0);
        fts_msleep(FTS_CMD_START_DELAY + (cnt * 4));
        ret = fts_read_bootid(ts_data, &chip_id[0]);
        if (ret < 0) {
            FTS_INFO("read boot id fail,retry:%d", cnt);
            continue;
        }

        ret = fts_get_chip_types(ts_data, chip_id[0], chip_id[1], INVALID);
        if (ret < 0) {
            FTS_INFO("can't get ic informaton,retry:%d", cnt);
            continue;
        }

        break;
    }

    if (cnt >= FTS_MAX_RETRIES_READ_BOOTID) {
        FTS_ERROR("get ic informaton fail");
        return -EIO;
    }

    FTS_INFO("get ic information, chip id = 0x%02x%02x(cid type=0x%x)",
             ts_data->ic_info.ids.chip_idh, ts_data->ic_info.ids.chip_idl,
             ts_data->ic_info.cid.type);

    return 0;
}

#if FTS_FOD_EN
static void fts_fod_set_reg(int value)
{
    int i = 0;
    u8 fod_val = value ? FTS_VAL_FOD_ENABLE : DISABLE;
    u8 regval = 0xFF;

    for (i = 0; i < FTS_MAX_RETRIES_WRITEREG; i++) {
        fts_read_reg(FTS_REG_FOD_MODE_EN, &regval);
        if (regval == fod_val)
            break;
        fts_write_reg(FTS_REG_FOD_MODE_EN, fod_val);
        fts_msleep(1);
    }

    if (i >= FTS_MAX_RETRIES_WRITEREG)
        FTS_ERROR("set fod mode to %x failed,reg_val:%x", fod_val, regval);
    else if (i > 0)
        FTS_INFO("set fod mode to %x successfully", fod_val);
}

void fts_fod_enable(int enable)
{
    struct fts_ts_data *ts_data = fts_data;

    ts_data->fod_fp_down = false;
    if (enable) {
        FTS_INFO("Fod enable");
        ts_data->fod_mode = ENABLE;
        fts_fod_set_reg(FTS_VAL_FOD_ENABLE);
    } else {
        FTS_INFO("Fod disable");
        ts_data->fod_mode = DISABLE;
        fts_fod_set_reg(DISABLE);
    }
}

// /*****************************************************************************
// * Name: fts_fod_readdata
// * Brief: read fod value from TP, check whether having FOD event or not,
// *        and report the state to host if need.
// *
// * Input: ts_data
// * Output:
// * Return: return negative code if error occurs,return 0 or 1 if success.
// *         return 0 if continue report finger touches.
// *         return 1(FTS_RETVAL_IGNORE_TOUCHES) if you want to ingore this
// *         finger reporting, As default, the following situation will report 1:
// *               a.System in suspend state, now not handle gesture.
// *****************************************************************************/
// static int fts_fod_readdata(struct fts_ts_data *ts_data)
// {
//     int ret = 0;
//     int fod_x = 0;
//     int fod_y = 0;
//     int fod_pointid = 0;
//     int fod_down = 0;
//     u8 fod_val[FTS_FOD_BUF_LEN] = { 0 };
//     u8 fod_cmd = FTS_REG_FOD_DATA;

//     ret = fts_read(&fod_cmd, 1, fod_val, FTS_FOD_BUF_LEN);
//     if (ret < 0) {
//         FTS_ERROR("read fod data failed,ret=%d", ret);
//         return ret;
//     }

//     if (fod_val[1] == 0x26) {
//         fod_pointid = fod_val[0];
//         fod_x = (fod_val[4] << 8) + fod_val[5];
//         fod_y = (fod_val[6] << 8) + fod_val[7];
//         fod_down = (fod_val[8] == 0) ? 1 : 0;
//         FTS_DEBUG("FOD data:%x %x %x %x[%x,%x][%x]", fod_val[0], fod_val[1],
//                   fod_val[2], fod_val[3], fod_x, fod_x, fod_val[8]);
//         if (fod_down) {
//             /* FOD down, need do something to tell host */
//             ts_data->fod_fp_down = true;
//         } else {
//             /* FOD up, need do something to tell host */
//             ts_data->fod_fp_down = false;
//         }

//         ret = (ts_data->suspended) ? FTS_RETVAL_IGNORE_TOUCHES : 0;
//     } else {
//         ret = 0;
//     }

//     return ret;
// }

static int fts_fod_recovery(struct fts_ts_data *ts_data)
{
    if (ts_data->fod_mode) {
        fts_fod_set_reg(FTS_VAL_FOD_ENABLE);
    }
    return 0;
}

/*****************************************************************************
* Name: fts_fod_checkdown
* Brief: check fod down event is triggered, it's used to reset TP or not when
*        resuming.
*
* Input: ts_data
* Output:
* Return: return 1 if having fod down event, or else return 0
*****************************************************************************/
static int fts_fod_checkdown(struct fts_ts_data *ts_data)
{
    return (ts_data->fod_mode && ts_data->fod_fp_down);
}

static int fts_fod_suspend(struct fts_ts_data *ts_data)
{
    ts_data->fod_fp_down = false;
    fts_fod_set_reg(FTS_VAL_FOD_ENABLE);
    return 0;
}

static int fts_fod_resume(struct fts_ts_data *ts_data)
{
    if (!fts_fod_checkdown(ts_data)) fts_fod_set_reg(FTS_VAL_FOD_ENABLE);
    ts_data->fod_fp_down = false;
    return 0;
}
#endif

/*****************************************************************************
 * Reprot related
 *****************************************************************************/
static void fts_show_touch_buffer(u8 *data, u32 datalen)
{
    u32 i = 0;
    u32 count = 0;
    char *tmpbuf = NULL;

    tmpbuf = kzalloc(1024, GFP_KERNEL);
    if (!tmpbuf) {
        FTS_ERROR("tmpbuf zalloc fail");
        return;
    }

    for (i = 0; i < datalen; i++) {
        count += snprintf(tmpbuf + count, 1024 - count, "%02X,", data[i]);
        if (count >= 1024)
            break;
    }
    FTS_DEBUG("touch_buf:%s", tmpbuf);


    kfree(tmpbuf);
    tmpbuf = NULL;

}

void fts_release_all_finger(void)
{
    struct fts_ts_data *ts_data = fts_data;
    struct input_dev *input_dev = ts_data->input_dev;
#if FTS_MT_PROTOCOL_B_EN
    u32 finger_count = 0;
    u32 max_touches = ts_data->pdata->max_touch_number;
#endif
#ifdef FTS_TOUCHSCREEN_FOD
    if (ts_data->finger_in_fod) {
        mutex_lock(&ts_data->report_mutex);
        fts_data->finger_in_fod = false;
        fts_data->overlap_area = 0;
        input_report_key(ts_data->input_dev, BTN_INFO, 0);
        input_report_abs(ts_data->input_dev, ABS_MT_WIDTH_MAJOR, 0);
        input_report_abs(ts_data->input_dev, ABS_MT_WIDTH_MINOR, 0);
        input_sync(ts_data->input_dev);
        FTS_INFO("ts fod up for suspend");
        /* fingerprint AuthState 1 means wrong fingerprint, skip update fod press status */
        if (ts_data->fingerprint_authstate == 0) {
            update_fod_press_status(0);
            FTS_INFO("fingerprint AuthState %d ts fod up for suspend\n", ts_data->fingerprint_authstate);
        } else {
            FTS_INFO("fingerprint AuthState %d means wrong fingerprint, skip\n", ts_data->fingerprint_authstate);
        }
        mutex_unlock(&ts_data->report_mutex);
    }
    FTS_INFO("finger_in_fod = %d", fts_data->finger_in_fod);
#endif

    mutex_lock(&ts_data->report_mutex);
#if FTS_MT_PROTOCOL_B_EN
    for (finger_count = 0; finger_count < max_touches; finger_count++) {
        input_mt_slot(input_dev, finger_count);
        input_mt_report_slot_state(input_dev, MT_TOOL_FINGER, false);
        // last_touch_events_collect(finger_count, 0);
    }
#else
    input_mt_sync(input_dev);
#endif
    input_report_key(input_dev, BTN_TOUCH, 0);
    input_sync(input_dev);

#if FTS_PEN_EN
    input_report_key(ts_data->pen_dev, BTN_TOOL_PEN, 0);
    input_report_key(ts_data->pen_dev, BTN_TOUCH, 0);
    input_sync(ts_data->pen_dev);
#endif

    ts_data->touch_points = 0;
    ts_data->key_state = 0;
    mutex_unlock(&ts_data->report_mutex);
}


/*****************************************************************************
 * Name: fts_input_report_key
 * Brief: process key events,need report key-event if key enable.
 *        if point's coordinate is in (x_dim-50,y_dim-50) ~ (x_dim+50,y_dim+50),
 *        need report it to key event.
 *        x_dim: parse from dts, means key x_coordinate, dimension:+-50
 *        y_dim: parse from dts, means key y_coordinate, dimension:+-50
 * Input:
 * Output:
 * Return: return 0 if it's key event, otherwise return error code
 *****************************************************************************/
static int fts_input_report_key(struct fts_ts_data *ts_data, struct ts_event *kevent)
{
    int i = 0;
    int x = kevent->x;
    int y = kevent->y;
    int *x_dim = &ts_data->pdata->key_x_coords[0];
    int *y_dim = &ts_data->pdata->key_y_coords[0];

    if (!ts_data->pdata->have_key)
        return -EINVAL;
    for (i = 0; i < ts_data->pdata->key_number; i++) {
        if ((x >= x_dim[i] - FTS_KEY_DIM) && (x <= x_dim[i] + FTS_KEY_DIM) &&
            (y >= y_dim[i] - FTS_KEY_DIM) && (y <= y_dim[i] + FTS_KEY_DIM)) {
            if (EVENT_DOWN(kevent->flag)
                && !(ts_data->key_state & (1 << i))) {
                input_report_key(ts_data->input_dev, ts_data->pdata->keys[i], 1);
                ts_data->key_state |= (1 << i);
                FTS_DEBUG("Key%d(%d,%d) DOWN!", i, x, y);
            } else if (EVENT_UP(kevent->flag)
                       && (ts_data->key_state & (1 << i))) {
                input_report_key(ts_data->input_dev, ts_data->pdata->keys[i], 0);
                ts_data->key_state &= ~(1 << i);
                FTS_DEBUG("Key%d(%d,%d) Up!", i, x, y);
            }
            return 0;
        }
    }
    return -EINVAL;
}

#if FTS_MT_PROTOCOL_B_EN
static int fts_input_report_b(struct fts_ts_data *ts_data, struct ts_event *events)
{
    int i = 0;
    int touch_down_point_cur = 0;
    int touch_point_pre = ts_data->touch_points;
    u32 max_touch_num = ts_data->pdata->max_touch_number;
    bool touch_event_coordinate = false;
    struct input_dev *input_dev = ts_data->input_dev;

    for (i = 0; i < ts_data->touch_event_num; i++) {
        if (fts_input_report_key(ts_data, &events[i]) == 0)
            continue;

        touch_event_coordinate = true;
        if (EVENT_DOWN(events[i].flag)) {
            input_mt_slot(input_dev, events[i].id);
            input_mt_report_slot_state(input_dev, MT_TOOL_FINGER, true);
#if FTS_REPORT_PRESSURE_EN
            input_report_abs(input_dev, ABS_MT_PRESSURE, events[i].p);
#endif
            /* FTS_DEBUG("fod_finger_skip%d,overlap_area%d,", ts_data->fod_finger_skip, ts_data->overlap_area); */
            if (!ts_data->fod_finger_skip && ts_data->overlap_area == 100 && !ts_data->suspended) {
                /* be useful when panel has been resumed */
                input_report_key(input_dev, BTN_INFO, 1);
                update_fod_press_status(1);
                FTS_INFO("Report_0x152 resume DOWN");
                /* mi_disp_set_fod_queue_work(1, true); */
            }

            input_report_abs(input_dev, ABS_MT_TOUCH_MAJOR, ts_data->overlap_area);
            input_report_abs(input_dev, ABS_MT_TOUCH_MINOR, events[i].minor);
            /* input_report_abs(input_dev, ABS_MT_WIDTH_MINOR, ts_data->overlap_area); */
            /* input_report_abs(input_dev, ABS_MT_TOUCH_MAJOR, events[i].area); */
            input_report_abs(input_dev, ABS_MT_POSITION_X, events[i].x);
            input_report_abs(input_dev, ABS_MT_POSITION_Y, events[i].y);
            touch_down_point_cur |= (1 << events[i].id);
            touch_point_pre |= (1 << events[i].id);

            if ((ts_data->log_level >= 3) ||
                ((ts_data->log_level >= 1) && (events[i].flag == FTS_TOUCH_DOWN))) {
                FTS_DEBUG("[B]P%d(%d, %d)[p:%d,tm:%d] DOWN!",
                          events[i].id, events[i].x, events[i].y,
                          events[i].p, events[i].area);
            }
            // last_touch_events_collect(events[i].id, 1);
        } else {
            input_mt_slot(input_dev, events[i].id);
            input_mt_report_slot_state(input_dev, MT_TOOL_FINGER, false);
            touch_point_pre &= ~(1 << events[i].id);
            if (ts_data->log_level >= 1)
                FTS_DEBUG("[B]P%d UP!", events[i].id);
            // last_touch_events_collect(events[i].id, 0);
        }
    }

    if (unlikely(touch_point_pre ^ touch_down_point_cur)) {
        for (i = 0; i < max_touch_num; i++) {
            if ((1 << i) & (touch_point_pre ^ touch_down_point_cur)) {
                if (ts_data->log_level >= 1)
                    FTS_DEBUG("[B]P%d UP!", i);
                input_mt_slot(input_dev, i);
                input_mt_report_slot_state(input_dev, MT_TOOL_FINGER, false);
                // last_touch_events_collect(i, 0);
            }
        }
    }

    if (touch_down_point_cur)
        input_report_key(input_dev, BTN_TOUCH, 1);
    else if (touch_event_coordinate || ts_data->touch_points) {
        if (ts_data->touch_points && (ts_data->log_level >= 1))
            FTS_DEBUG("[B]Points All Up!");
        input_report_key(input_dev, BTN_TOUCH, 0);
    }

    ts_data->touch_points = touch_down_point_cur;
    input_sync(input_dev);
    return 0;
}
#else
static int fts_input_report_a(struct fts_ts_data *ts_data, struct ts_event *events)
{
    int i = 0;
    int touch_down_point_num_cur = 0;
    bool touch_event_coordinate = false;
    struct input_dev *input_dev = ts_data->input_dev;

    for (i = 0; i < ts_data->touch_event_num; i++) {
        if (fts_input_report_key(ts_data, &events[i]) == 0) {
            continue;
        }

        touch_event_coordinate = true;
        if (EVENT_DOWN(events[i].flag)) {
            input_report_abs(input_dev, ABS_MT_TRACKING_ID, events[i].id);
#if FTS_REPORT_PRESSURE_EN
            input_report_abs(input_dev, ABS_MT_PRESSURE, events[i].p);
#endif
            input_report_abs(input_dev, ABS_MT_TOUCH_MAJOR, events[i].area);
            input_report_abs(input_dev, ABS_MT_POSITION_X, events[i].x);
            input_report_abs(input_dev, ABS_MT_POSITION_Y, events[i].y);
            input_mt_sync(input_dev);

            touch_down_point_num_cur++;
            if ((ts_data->log_level >= 2) ||
                ((ts_data->log_level == 1) && (events[i].flag == FTS_TOUCH_DOWN))) {
                FTS_DEBUG("[A]P%d(%d, %d)[p:%d,tm:%d] DOWN!",
                          events[i].id, events[i].x, events[i].y,
                          events[i].p, events[i].area);
            }
        }
    }

    if (touch_down_point_num_cur)
        input_report_key(input_dev, BTN_TOUCH, 1);
    else if (touch_event_coordinate || ts_data->touch_points) {
        if (ts_data->touch_points && (ts_data->log_level >= 1))
            FTS_DEBUG("[A]Points All Up!");
        input_report_key(input_dev, BTN_TOUCH, 0);
        input_mt_sync(input_dev);
    }

    ts_data->touch_points = touch_down_point_num_cur;
    input_sync(input_dev);
    return 0;
}
#endif

#if FTS_PEN_EN
static int fts_input_pen_report(struct fts_ts_data *ts_data, u8 *pen_buf)
{
    struct input_dev *pen_dev = ts_data->pen_dev;
    struct pen_event *pevt = &ts_data->pevent;

    /* get information of stylus */
    pevt->inrange = (pen_buf[2] & 0x20) ? 1 : 0;
    pevt->tip = (pen_buf[2] & 0x01) ? 1 : 0;
    pevt->flag = pen_buf[3] >> 6;
    pevt->id = pen_buf[5] >> 4;
    pevt->x = ((pen_buf[3] & 0x0F) << 8) + pen_buf[4];
    pevt->y = ((pen_buf[5] & 0x0F) << 8) + pen_buf[6];
    pevt->p = ((pen_buf[7] & 0x0F) << 8) + pen_buf[8];
    pevt->tilt_x = (short)((pen_buf[9] << 8) + pen_buf[10]);
    pevt->tilt_y = (short)((pen_buf[11] << 8) + pen_buf[12]);
    pevt->azimuth = ((pen_buf[13] << 8) + pen_buf[14]);
    pevt->tool_type = BTN_TOOL_PEN;

    input_report_key(pen_dev, BTN_STYLUS, !!(pen_buf[2] & 0x02));
    input_report_key(pen_dev, BTN_STYLUS2, !!(pen_buf[2] & 0x08));

    switch (ts_data->pen_etype) {
    case STYLUS_DEFAULT:
        if (pevt->tip && pevt->p) {
            if ((ts_data->log_level >= 2) || (!pevt->down))
                FTS_DEBUG("[PEN]x:%d,y:%d,p:%d,tip:%d,flag:%d,tilt:%d,%d DOWN",
                          pevt->x, pevt->y, pevt->p, pevt->tip, pevt->flag,
                          pevt->tilt_x, pevt->tilt_y);
            input_report_abs(pen_dev, ABS_X, pevt->x);
            input_report_abs(pen_dev, ABS_Y, pevt->y);
            input_report_abs(pen_dev, ABS_PRESSURE, pevt->p);
            input_report_abs(pen_dev, ABS_TILT_X, pevt->tilt_x);
            input_report_abs(pen_dev, ABS_TILT_Y, pevt->tilt_y);
            input_report_key(pen_dev, BTN_TOUCH, 1);
            input_report_key(pen_dev, BTN_TOOL_PEN, 1);
            pevt->down = 1;
        } else if (!pevt->tip && pevt->down) {
            FTS_DEBUG("[PEN]x:%d,y:%d,p:%d,tip:%d,flag:%d,tilt:%d,%d UP",
                      pevt->x, pevt->y, pevt->p, pevt->tip, pevt->flag,
                      pevt->tilt_x, pevt->tilt_y);
            input_report_abs(pen_dev, ABS_X, pevt->x);
            input_report_abs(pen_dev, ABS_Y, pevt->y);
            input_report_abs(pen_dev, ABS_PRESSURE, pevt->p);
            input_report_key(pen_dev, BTN_TOUCH, 0);
            input_report_key(pen_dev, BTN_TOOL_PEN, 0);
            pevt->down = 0;
        }
        input_sync(pen_dev);
        break;
    case STYLUS_HOVER:
        if (ts_data->log_level >= 1)
            FTS_DEBUG("[PEN][%02X]x:%d,y:%d,p:%d,tip:%d,flag:%d,tilt:%d,%d,%d",
                      pen_buf[2], pevt->x, pevt->y, pevt->p, pevt->tip,
                      pevt->flag, pevt->tilt_x, pevt->tilt_y, pevt->azimuth);
        input_report_abs(pen_dev, ABS_X, pevt->x);
        input_report_abs(pen_dev, ABS_Y, pevt->y);
        input_report_abs(pen_dev, ABS_Z, pevt->azimuth);
        input_report_abs(pen_dev, ABS_PRESSURE, pevt->p);
        input_report_abs(pen_dev, ABS_TILT_X, pevt->tilt_x);
        input_report_abs(pen_dev, ABS_TILT_Y, pevt->tilt_y);
        input_report_key(pen_dev, BTN_TOOL_PEN, EVENT_DOWN(pevt->flag));
        input_report_key(pen_dev, BTN_TOUCH, pevt->tip);
        input_sync(pen_dev);
        break;
    default:
        FTS_ERROR("Unknown stylus event");
        break;
    }

    return 0;
}
#endif

int fts_read_and_report_foddata(struct fts_ts_data *data)
{
#if defined(FOCAL_GESTURE_DEBUG_SUPPORT)
    u8 buf[FTS_GES_DEBUG_MODE01_LEN] = { 0 };
#elif defined(FOCAL_SUPPORT_FOD_DEBUG)
    u8 buf[FTS_GES_READ_FOD_LEN] = { 0 };
#else
    u8 buf[9] = { 0 };
#endif

#ifdef CONFIG_FOCAL_HWINFO
    char ch[64] = {0x00,};
#endif
    int ret;
    int x, y, z, w;
    data->touch_fod_addr = FTS_REG_FOD_OUTPUT_ADDRESS;
    FTS_INFO("data->touch_fod_size %d", data->touch_fod_size);
    if (data->touch_fod_size > sizeof(buf)) {
        FTS_ERROR("touch_fod_size %d exceeds buf size %zu", data->touch_fod_size, sizeof(buf));
        return -EINVAL;
    }
    ret = fts_read(&data->touch_fod_addr, 1, buf, data->touch_fod_size);
    if (ret < 0) {
        FTS_ERROR("read fod failed, ret:%d", ret);
        return ret;
    }
#ifdef FOCAL_SUPPORT_FOD_DEBUG
    if (debug_log_level >= FTS_LOG_DEBUG) {
        fts_show_touch_buffer(&buf[0], FTS_GES_READ_FOD_LEN);
    }
#endif
#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    {
        FTS_INFO("gesture_debug: trigger=gesture_irq, user_mode=%d, e7_mode=0x%02x(%s), read_reg=%s, read_len=%d, ret=%d",
                 fts_gesture_debug_cmd_mode(data->debug_mode), data->debug_mode,
                 fts_gesture_debug_mode_name(data->debug_mode),
                 fts_gesture_debug_reg_name(data->debug_mode), data->touch_fod_size, ret);
        fts_show_touch_buffer_info(buf, data->touch_fod_size);
    }
#endif
    /*
     * buf[0]: point id
     * buf[1]:event type， 0x24 is doubletap, 0x25 is single tap, 0x26 is fod pointer event
     * buf[2]: touch area/fod down area
     * buf[3]: touch area
     * buf[4-7]: x,y position
     * buf[8]:pointer up or down, 0 is down, 1 is up
     */
    switch (buf[1]) {
    case 0x24:
        if (!(data->gesture_status & GESTURE_DOUBLETAP_EVENT)) {
            FTS_INFO("DoubleClick detected but doubletap not enabled, skip\n");
            break;
        }
        FTS_INFO("DoubleClick Gesture detected, Wakeup panel\n");
        input_report_key(data->input_dev, KEY_WAKEUP, 1);
        input_sync(data->input_dev);
        input_report_key(data->input_dev, KEY_WAKEUP, 0);
        input_sync(data->input_dev);
#ifdef CONFIG_FOCAL_HWINFO
        data->dbclick_count++;
        snprintf(ch, sizeof(ch), "%d", data->dbclick_count);
        update_hw_monitor_info(HWMON_CONPONENT_NAME, HWMON_KEY_DBCLICK_COUNT, ch);
#endif
        break;
    case 0x25:
        if (!(data->gesture_status & GESTURE_SINGLETAP_EVENT)) {
            FTS_INFO("SingleTap detected but singletap not enabled, skip\n");
            break;
        }
        if (driver_get_touch_mode(TOUCH_ID, Touch_Nonui_Mode) != 0) {
            FTS_INFO("nonui_status is one/two, don't report key goto\n");
            return 0;
        }
        FTS_INFO("FOD status report KEY_GOTO\n");
        input_report_key(data->input_dev, KEY_GOTO, 1);
        input_sync(data->input_dev);
        input_report_key(data->input_dev, KEY_GOTO, 0);
        input_sync(data->input_dev);
        break;
    case 0x26:
        x = (buf[4] << 8) | buf[5];
        y = (buf[6] << 8) | buf[7];
        x *= data->pdata->super_resolution_factors;
        y *= data->pdata->super_resolution_factors;
        z = buf[3];
        w = buf[2];
        FTS_DEBUG("FTS:read fod data: 0x%2x 0x%2x 0x%2x 0x%2x 0x%2x anxis_x: %d anxis_y: %d, factors:%d\n",
                  buf[0], buf[1], buf[2], buf[3], buf[8], x, y, data->pdata->super_resolution_factors);
        if (buf[8] == 0) {
            mutex_lock(&data->report_mutex);
            if (!data->fod_finger_skip)
                data->overlap_area = 100;
            if (data->old_point_id != buf[0]) {
                if (data->old_point_id == 0xff)
                    data->old_point_id = buf[0];
                else
                    data->point_id_changed = true;
            }
            data->finger_in_fod = true;
            if (data->suspended && driver_get_touch_mode(TOUCH_ID, Touch_Fod_Enable) == 0) {
                FTS_INFO("Panel off, don't report touch down event\n");
                mutex_unlock(&data->report_mutex);
                return 0;
            }
            if (driver_get_touch_mode(TOUCH_ID, Touch_Nonui_Mode) == 2) {
                FTS_INFO("nonui_status is two, don't report 152\n");
                mutex_unlock(&data->report_mutex);
                return 0;
            }
            if (!data->fod_finger_skip && data->finger_in_fod) {
                input_mt_slot(data->input_dev, buf[0]);
                input_mt_report_slot_state(data->input_dev, MT_TOOL_FINGER, 1);
                input_report_key(data->input_dev, BTN_INFO, 1);
                update_fod_press_status(1);
                /* mi_disp_set_fod_queue_work(1, true); */
                input_report_key(data->input_dev, BTN_TOUCH, 1);
                input_report_key(data->input_dev, BTN_TOOL_FINGER, 1);
                input_report_abs(data->input_dev, ABS_MT_POSITION_X, x);
                input_report_abs(data->input_dev, ABS_MT_POSITION_Y, y);
                input_report_abs(data->input_dev, ABS_MT_TOUCH_MAJOR, z);
                input_report_abs(data->input_dev, ABS_MT_TOUCH_MINOR, w);
                input_report_abs(data->input_dev, ABS_MT_WIDTH_MAJOR, data->overlap_area);
                input_report_abs(data->input_dev, ABS_MT_WIDTH_MINOR, data->overlap_area);
                input_report_abs(data->input_dev, ABS_MT_PRESSURE, z);
                input_sync(data->input_dev);
                FTS_INFO("Report_0x152 suspend DOWN report_area %d sucess for miui", data->overlap_area);
            }
            mutex_unlock(&data->report_mutex);
        } else {
            input_report_key(data->input_dev, BTN_INFO, 0);
            update_fod_press_status(0);
            /* mi_disp_set_fod_queue_work(0, true); */
            input_sync(data->input_dev);
            data->finger_in_fod = false;
            data->fod_finger_skip = false;
            data->old_point_id = 0xff;
            data->point_id_changed = false;
            FTS_INFO("Report_0x152 UP for FingerPrint\n");
            data->overlap_area = 0;
            if (!data->suspended) {
                if (!driver_get_touch_mode(TOUCH_ID, Touch_Fod_Enable)) {
                    /* Turn off FOD enable in the CF register after fingerprint unlocking is successful and FOD finger is up */
                    fts_fod_reg_write(FTS_REG_GESTURE_FOD_ON, false);
                    FTS_INFO("Turn off FOD enable in the CF register successfully.\n");
                }
                FTS_INFO("FTS:touch is not in suspend state, report x,y value by touch nomal report\n");
                return -EINVAL;
            }
            mutex_lock(&data->report_mutex);
            input_mt_slot(data->input_dev, buf[0]);
            input_mt_report_slot_state(data->input_dev, MT_TOOL_FINGER, 0);
            input_report_key(data->input_dev, BTN_TOUCH, 0);
            input_report_abs(data->input_dev, ABS_MT_TRACKING_ID, -1);
            input_sync(data->input_dev);
            mutex_unlock(&data->report_mutex);
        }
        break;
    default:
        data->overlap_area = 0;
        if (data->suspended) {
            if ((buf[0] == 0xFF) && (buf[1] == 0xFF) && (buf[2] == 0xFF)) {
                FTS_ERROR("fod buf is 0xFF in suspend, trigger recovery");
                fts_tp_state_recovery(data);
            }
            return 0;
        } else {
            FTS_INFO("FTS:touch is not in suspend state, event type:%d", buf[1]);
            return -EINVAL;
        }
        break;
    }
    return 0;
}

static int fts_read_touchdata(struct fts_ts_data *ts_data, u8 *buf)
{
    int ret = 0;
    ts_data->touch_addr = 0x01;
    ret = fts_read(&ts_data->touch_addr, 1, buf, ts_data->touch_size);
    if (((0xEF == buf[1]) && (0xEF == buf[2]) && (0xEF == buf[3]))
        || ((ret < 0) && (0xEF == buf[0]))) {
        fts_release_all_finger();
        /* check if need recovery fw */
        fts_fw_recovery();
        ts_data->fw_is_running = true;
        return 1;
    } else if (ret < 0) {
        FTS_ERROR("touch data(%x) abnormal,ret:%d", buf[1], ret);
        return ret;
    }

#ifdef FOCAL_SUPPORT_FOD_DEBUG
    if (debug_log_level >= FTS_LOG_DEBUG) {
        FTS_ERROR("touch ts_data->suspended:%s", ts_data->suspended?"true":"false");
    }
#endif

    if (!ts_data->enable_touch_raw) {
#ifdef FTS_XIAOMI_TOUCHFEATURE
        if (ts_data->palm_sensor_switch)
            fts_read_palm_data();
#endif
    }

    return ret;
}

static int fts_read_parse_touchdata(struct fts_ts_data *ts_data, u8 *touch_buf)
{
    int ret = 0;
    u8 gesture_en = 0xFF;

#ifdef CRC_CHECK
#if defined(SOC_LITTLE_ENDIAN) && SOC_LITTLE_ENDIAN
    u32 buf_size = 0;
    u32 temp_len = 0;
    u32 i = 0;
    u32 j = 0;
    char temp = 0;
#endif
    int32_t crc_value_cur = 0;
    int32_t crc_value = 0;
    int32_t crc_value_not = 0;
    bool crc_result = false;
#endif
    //此处初始化为一个特殊值，与固件上电值0xFF区分开
    memset(touch_buf, 0x55, FTS_MAX_TOUCH_BUF);
    ts_data->ta_size = ts_data->touch_size;

    /* read touch data */
    ret = fts_read_touchdata(ts_data, touch_buf);
    if (ret < 0) {
        FTS_ERROR("read touch data fails");
        return TOUCH_ERROR;
    }

#ifdef CRC_CHECK
    crc_value_cur = thp_crc32_check(&touch_buf[20], (ts_data->touch_size - 20));
    crc_value = (touch_buf[4] << 24) + (touch_buf[5] << 16) + (touch_buf[6] << 8) + touch_buf[7];
    crc_value_not = (touch_buf[12] << 24) + (touch_buf[13] << 16) + (touch_buf[14] << 8) + touch_buf[15];
    if ((crc_value_cur == crc_value) && (crc_value + crc_value_not == 0xFFFFFFFF))
        crc_result = true;


#if defined(SOC_LITTLE_ENDIAN) && SOC_LITTLE_ENDIAN
    buf_size = sizeof(buf_len) / sizeof(u32);
    j = 0;
    for (i = 0; i < buf_size; i++) {
        if ((buf_len[i] == 2) || (buf_len[i] > 4)) {
            temp_len = buf_len[i];
            while ( temp_len) {
                temp = touch_buf[j];
                touch_buf[j] = touch_buf[j + 1];
                touch_buf[j + 1] = temp;
                j = j + 2;
                temp_len = temp_len - 2;
            }
        } else if (buf_len[i] == 4) {
            temp = touch_buf[j];
            touch_buf[j] = touch_buf[j + 3];
            touch_buf[j + 3] = temp;
            temp = touch_buf[j + 1];
            touch_buf[j + 1] = touch_buf[j + 2];
            touch_buf[j + 2] = temp;
            j = j + 4;
        } else if (buf_len[i] == 1) {
            j = j + 1;
        } else {
            FTS_ERROR("buffer len error,buf_len[%d] = %d!!!", i, buf_len[i]);
            return TOUCH_ERROR;
        }
    }

#endif

    fts_frame_parse_data(ts_data, (struct frame_afe_data *) touch_buf, crc_result);

#endif

    if (ts_data->log_level >= 3)
        fts_show_touch_buffer(touch_buf, ts_data->ta_size);

    if (ret)
        return TOUCH_IGNORE;

    /* gesture */
    if ((ts_data->suspended && ts_data->gesture_support) || ts_data->finger_in_fod) {
        ret = fts_read_reg(FTS_REG_GESTURE_EN, &gesture_en);
        //由于fts_ts_resume 函数中会写 D0 = 0，
        //这里存在一个时序问题：这里读D0时，可能 resume 函数中刚好写完 D0 = 0，
        //这里读到D0 = 0，导致不会返回 TOUCH_GESTURE，从而认为需要做recovery
        if ((ret >= 0 && gesture_en != DISABLE) || !ts_data->suspended)
            return TOUCH_GESTURE;
        FTS_WARNING("gesture not enable in fw, don't process gesture");
    }

    if ((touch_buf[1] == 0xFF) && (touch_buf[2] == 0xFF)
        && (touch_buf[3] == 0xFF) && (touch_buf[4] == 0xFF)) {
        FTS_INFO("touch buff is 0xff, need recovery state");
        return TOUCH_FW_INIT;
    }

    return ((touch_buf[FTS_TOUCH_E_NUM] >> 4) & 0x0F);
}

#ifdef TOUCH_THP_SUPPORT
static int fts_read_framedata(struct fts_ts_data *ts_data, u8 *frame_buf, u32 len)
{
    int ret = 0;
    ts_data->touch_addr = FTS_FRAME_DATA_ADDR;
    ret = fts_read(&ts_data->touch_addr, 1, frame_buf, len);
    if (ret)
        FTS_ERROR("read frame failed, ret: %d", ret);

    return ret;
}

#ifdef TOUCH_DUMP_TIC_SUPPORT

#define SINGLE_LOG_MAX_LEN  1024 /* A single log can print 18 * 6 rawdata */
#define TX_PRINT_MAX_NUM    6
static void show_raw(u8 *data, u64 cnt, int tx, int rx)
{
    int size = tx * rx;
    char str[SINGLE_LOG_MAX_LEN] = "";
    int i, j, col;
    size_t copy_num = sizeof(u16);
    u16 raw_data = 0;
    size_t offset = 0;
    uint16_t frame_no = 0;

    if (!data || !rx || !tx)
        return;

    memcpy(&frame_no, data, sizeof(uint16_t));
    offset = offsetof(struct ST_RepotDbgBufThp, frame_data);

    sprintf(str + strlen(str), "[FTS]");
    for (i = 0, j = 0, col = 0; i < size; i++) {
        memcpy(&raw_data, data + offset + copy_num * (j++ * tx + col), copy_num);
        sprintf(str + strlen(str), "%5d,", (int)raw_data);
        if (j == rx) {
            j = 0;
            col++;
            if (col % TX_PRINT_MAX_NUM == 0) {
                FTS_VERBOSE("TX%d ~ TX%d (cnt:%llu, frame_no:%hu):\n%s",
                            (col - TX_PRINT_MAX_NUM), col - 1, cnt, frame_no, str);
                memset(str, 0, sizeof(str));
                sprintf(str + strlen(str), "[FTS]");
            } else if (i == size - 1) {
                FTS_VERBOSE("TX%d ~ TX%d (cnt:%llu, frame_no:%hu):\n%s",
                            ((col / TX_PRINT_MAX_NUM) * TX_PRINT_MAX_NUM), col - 1, cnt, frame_no, str);
            } else {
                sprintf(str + strlen(str), "\n[FTS]");
            }
        }
    }
}

static int fts_htc_dump_tic(struct fts_ts_data *ts_data, struct tp_frame *tp_frame)
{
    int ret;

    tp_frame->dump_type = ts_data->dump_type;
    FTS_VERBOSE("enable_touch_raw:%d, dump_type:%d",
                ts_data->enable_touch_raw, ts_data->dump_type);
    memset(tp_frame->thp_dbg_buf, 0, sizeof(struct ST_RepotDbgBufThp));

    if (!ts_data->enable_touch_raw || !ts_data->dump_type) {
        FTS_VERBOSE("not support");
        return 0;
    }

    if (ts_data->report_rate_status >= 480 && !ts_data->force_tic_dump) {
        return 0;
    }

    ts_data->touch_addr = FTS_DEBUG_DATA_ADDR;
    ret = fts_read(&ts_data->touch_addr, 1,
                   tp_frame->thp_dbg_buf, sizeof(struct ST_RepotDbgBufThp));
    if (ret) {
        FTS_ERROR("failed get tic raw data, ret: %d", ret);
        return ret;
    }

#ifdef FOCAL_SUPPORT_FOD_DEBUG
    if (debug_log_level >= FTS_LOG_VERBOSE) {
        show_raw(&tp_frame->thp_dbg_buf[0], tp_frame->frame_cnt,
                 fts_get_tx_num(), fts_get_rx_num());
    }
#endif

    return ret;
}
#endif /* TOUCH_DUMP_TIC_SUPPORT */
#endif /* TOUCH_THP_SUPPORT */

static int fts_irq_read_report(struct fts_ts_data *ts_data)
{
    int i = 0;
    int max_touch_num = ts_data->pdata->max_touch_number;
    int touch_etype = 0;
    u8 event_num = 0;
    u8 finger_num = 0;
    u8 pointid = 0;
    u8 base = 0;
    u8 *touch_buf = ts_data->touch_buf;
    struct ts_event *events = ts_data->events;

#ifdef TOUCH_THP_SUPPORT
    int ret = 0;
    struct tp_frame *tp_frame = NULL;
    static u64 frame_cnt = 0;
    struct timespec64 ts;
    struct rtc_time tm;
    int ic_head_cnt = 0;
    char protocol_type, protocol_version;

    if (ts_data->enable_touch_raw && !ts_data->suspended) {
        tp_frame = (struct tp_frame *)get_raw_data_base(TOUCH_ID);
        if (tp_frame == NULL)
            return -EINVAL;

        ret = fts_read_framedata(ts_data, (u8 *)tp_frame->thp_frame_buf, ts_data->touch_size);
        protocol_type = tp_frame->thp_frame_buf[0];
        protocol_version = tp_frame->thp_frame_buf[1];
        if ((ret == 0) && protocol_type && protocol_version) {
            ktime_get_real_ts64(&ts);
            tp_frame->time_ns = timespec64_to_ns(&ts);
            rtc_time64_to_tm(ts.tv_sec, &tm);
            tp_frame->frame_cnt = frame_cnt++;
            tp_frame->fod_pressed = ts_data->finger_in_fod;
            tp_frame->fod_trackingId = 0;
#ifdef TOUCH_DUMP_TIC_SUPPORT
            fts_htc_dump_tic(ts_data, tp_frame);
#endif /* TOUCH_DUMP_TIC_SUPPORT */
            notify_raw_data_update(TOUCH_ID);
            rtc_time64_to_tm(ts.tv_sec, &tm);
            ic_head_cnt = (tp_frame->thp_frame_buf[2] << 8) + (tp_frame->thp_frame_buf[3]);
            FTS_VERBOSE("frame size: %d, frame data index: %d", ts_data->touch_size, ic_head_cnt);
            FTS_VERBOSE("frame_head %*ph", 16, (u8 *)&tp_frame->thp_frame_buf);
            return 0;
        } else {
            FTS_ERROR("get frame data failed!, ret: %d", ret);
            return -EINVAL;
        }
    }
#endif /*TOUCH_THP_SUPPORT*/

    touch_etype = fts_read_parse_touchdata(ts_data, touch_buf);

    /* adjust log_level to output touch_buf when necessary */
    if (ts_data->log_level >= 2) {
        fts_show_touch_buffer(touch_buf, ts_data->touch_size);
    }

    switch (touch_etype) {
    case TOUCH_DEFAULT: {
        finger_num = touch_buf[FTS_TOUCH_E_NUM] & 0x0F;
        if (finger_num > max_touch_num) {
            FTS_ERROR("invalid point_num(%d)", finger_num);
            return -EIO;
        }

        for (i = 0; i < max_touch_num; i++) {
            base = FTS_ONE_TCH_LEN * i + 2;
            pointid = (touch_buf[FTS_TOUCH_OFF_ID_YH + base]) >> 4;
            if (pointid >= FTS_MAX_ID)
                break;
            else if (pointid >= max_touch_num) {
                FTS_ERROR("ID(%d) beyond max_touch_number", pointid);
                return -EINVAL;
            }

            events[i].id = pointid;
            events[i].flag = touch_buf[FTS_TOUCH_OFF_E_XH + base] >> 6;

            if (ts_data->pdata->super_resolution_factors == 10) {
                events[i].x = ((touch_buf[FTS_TOUCH_OFF_E_XH + base] & 0x0F) << 11)
                              + ((touch_buf[FTS_TOUCH_OFF_XL + base] & 0xFF) << 3)
                              + (((touch_buf[FTS_TOUCH_OFF_PRE + base] & 0xC0) >> 6) << 1)
                              + ((touch_buf[FTS_TOUCH_OFF_E_XH + base] & 0x20) >> 5);
                events[i].y = ((touch_buf[FTS_TOUCH_OFF_ID_YH + base] & 0x0F) << 11)
                              + ((touch_buf[FTS_TOUCH_OFF_YL + base] & 0xFF) << 3)
                              + (((touch_buf[FTS_TOUCH_OFF_PRE + base] & 0x30) >> 4) << 1)
                              + ((touch_buf[FTS_TOUCH_OFF_ID_YH + base] & 0x10) >> 4);
                events[i].area = touch_buf[FTS_TOUCH_OFF_AREA + base] & 0x7F;
                events[i].p = touch_buf[FTS_TOUCH_OFF_PRE + base] & 0x0F;
            } else {
                events[i].x = ((touch_buf[FTS_TOUCH_OFF_E_XH + base] & 0x0F) << 8)
                              + (touch_buf[FTS_TOUCH_OFF_XL + base] & 0xFF);
                events[i].y = ((touch_buf[FTS_TOUCH_OFF_ID_YH + base] & 0x0F) << 8)
                              + (touch_buf[FTS_TOUCH_OFF_YL + base] & 0xFF);
                events[i].p = touch_buf[FTS_TOUCH_OFF_PRE + base];
                events[i].area = touch_buf[FTS_TOUCH_OFF_AREA + base];
            }
            FTS_DEBUG("x:%d,y:%d", events[i].x, events[i].y);

            if (events[i].p <= 0)
                events[i].p = 0x3F;
            if (events[i].area <= 0)
                events[i].area = 0x09;

            event_num++;
            if (EVENT_DOWN(events[i].flag) && (finger_num == 0)) {
                FTS_INFO("abnormal touch data from fw");
                return -EIO;
            }
        }

        if (event_num == 0) {
            FTS_INFO("no touch point information(%02x)", touch_buf[2]);
            return -EIO;
        }
        ts_data->touch_event_num = event_num;

        mutex_lock(&ts_data->report_mutex);
#if FTS_MT_PROTOCOL_B_EN
        fts_input_report_b(ts_data, events);
#else
        fts_input_report_a(ts_data, events);
#endif
        mutex_unlock(&ts_data->report_mutex);
        break;
    }

#if FTS_PEN_EN
    case TOUCH_PEN:
        mutex_lock(&ts_data->report_mutex);
        fts_input_pen_report(ts_data, touch_buf);
        mutex_unlock(&ts_data->report_mutex);
        break;
#endif

    case TOUCH_PROTOCOL_v2: {
        event_num = touch_buf[FTS_TOUCH_E_NUM] & 0x0F;
        if (!event_num || (event_num > max_touch_num)) {
            FTS_ERROR("invalid touch event num(%d)", event_num);
            return -EIO;
        }

        ts_data->touch_event_num = event_num;

        for (i = 0; i < event_num; i++) {
            /* base = FTS_ONE_TCH_LEN_V2 * i + 4;
            pointid = (touch_buf[FTS_TOUCH_OFF_ID_YH + base]) >> 4;
            if (pointid >= FTS_MAX_ID)
                break;
            else if (pointid >= max_touch_num) {
                FTS_ERROR("ID(%d) beyond max_touch_number", pointid);
                return -EINVAL;
            }*/

            base = FTS_ONE_TCH_LEN_V2 * i + 4;
            pointid = (touch_buf[FTS_TOUCH_OFF_ID_YH + base]) >> 4;
            if (pointid >= max_touch_num) {
                FTS_ERROR("touch point ID(%d) beyond max_touch_number(%d)",
                          pointid, max_touch_num);
                return -EINVAL;
            }

            events[i].id = pointid;
            events[i].flag = touch_buf[FTS_TOUCH_OFF_E_XH + base] >> 6;

            events[i].x = ((touch_buf[FTS_TOUCH_OFF_E_XH + base] & 0x0F) << 12) \
                          + ((touch_buf[FTS_TOUCH_OFF_XL + base] & 0xFF) << 4) \
                          + ((touch_buf[FTS_TOUCH_OFF_PRE + base] >> 4) & 0x0F);

            events[i].y = ((touch_buf[FTS_TOUCH_OFF_ID_YH + base] & 0x0F) << 12) \
                          + ((touch_buf[FTS_TOUCH_OFF_YL + base] & 0xFF) << 4) \
                          + (touch_buf[FTS_TOUCH_OFF_PRE + base] & 0x0F);

            events[i].x = events[i].x * ts_data->pdata->super_resolution_factors / FTS_HI_RES_X_MAX;
            events[i].y = events[i].y * ts_data->pdata->super_resolution_factors / FTS_HI_RES_X_MAX;
            events[i].area = touch_buf[FTS_TOUCH_OFF_AREA + base];
            events[i].minor = touch_buf[FTS_TOUCH_OFF_MINOR + base];
            events[i].p = 0x3F;

            if (events[i].area <= 0) events[i].area = 0x09;
            if (events[i].minor <= 0) events[i].minor = 0x09;
        }

        mutex_lock(&ts_data->report_mutex);

#if FTS_MT_PROTOCOL_B_EN
        fts_input_report_b(ts_data, events);
#else
        fts_input_report_a(ts_data, events);
#endif
        mutex_unlock(&ts_data->report_mutex);
        break;
    }

    case TOUCH_EXTRA_MSG: {
        if (!ts_data->touch_analysis_support) {
            FTS_ERROR("touch_analysis is disabled");
            return -EINVAL;
        }

        event_num = touch_buf[FTS_TOUCH_E_NUM] & 0x0F;
        if (!event_num || (event_num > max_touch_num)) {
            FTS_ERROR("invalid touch event num(%d)", event_num);
            return -EIO;
        }

        ts_data->touch_event_num = event_num;
        for (i = 0; i < event_num; i++) {
            base = FTS_ONE_TCH_LEN * i + 4;
            pointid = (touch_buf[FTS_TOUCH_OFF_ID_YH + base]) >> 4;
            if (pointid >= max_touch_num) {
                FTS_ERROR("touch point ID(%d) beyond max_touch_number(%d)",
                          pointid, max_touch_num);
                return -EINVAL;
            }

            events[i].id = pointid;
            events[i].flag = touch_buf[FTS_TOUCH_OFF_E_XH + base] >> 6;
            events[i].x = ((touch_buf[FTS_TOUCH_OFF_E_XH + base] & 0x0F) << 8)
                          + (touch_buf[FTS_TOUCH_OFF_XL + base] & 0xFF);
            events[i].y = ((touch_buf[FTS_TOUCH_OFF_ID_YH + base] & 0x0F) << 8)
                          + (touch_buf[FTS_TOUCH_OFF_YL + base] & 0xFF);
            events[i].p = touch_buf[FTS_TOUCH_OFF_PRE + base];
            events[i].area = touch_buf[FTS_TOUCH_OFF_AREA + base];
            if (events[i].p <= 0)
                events[i].p = 0x3F;
            if (events[i].area <= 0)
                events[i].area = 0x09;
        }

        mutex_lock(&ts_data->report_mutex);
#if FTS_MT_PROTOCOL_B_EN
        fts_input_report_b(ts_data, events);
#else
        fts_input_report_a(ts_data, events);
#endif
        mutex_unlock(&ts_data->report_mutex);
        break;
    }

    case TOUCH_GESTURE:
        if (fts_gesture_readdata(ts_data, touch_buf) != 0) {
            FTS_ERROR("fail to get gesture data in irq handler");
        }
        break;

    case TOUCH_FW_INIT:
        fts_release_all_finger();
        fts_tp_state_recovery(ts_data);
        break;

    case TOUCH_IGNORE:
    case TOUCH_ERROR:
        break;

    default:
        FTS_INFO("unknown touch event(%d)", touch_etype);
        break;
    }

    return 0;
}

static irqreturn_t fts_irq_handler(int irq, void *data)
{
    struct fts_ts_data *ts_data = fts_data;
    static struct task_struct *touch_task = NULL;
    struct sched_param par = { .sched_priority = MAX_RT_PRIO - 1};

    if (touch_task == NULL) {
        touch_task = current;
        sched_setscheduler_nocheck(touch_task, SCHED_FIFO, &par);
    }

    if (ts_data->suspended) {
        FTS_INFO("IRQ in suspend: gesture_support=%d, gesture_status=0x%x, gesture_cmd=0x%x, debug_mode=0x%x",
                 ts_data->gesture_support, ts_data->gesture_status,
                 ts_data->gesture_cmd, ts_data->debug_mode);
    }
#ifdef FOCAL_SUPPORT_FOD_DEBUG
    if (debug_log_level >= FTS_LOG_DEBUG) {
        FTS_ERROR("touch ts_data->suspended:%s, ts_data->pm_suspend:%s", ts_data->suspended?"true":"false", ts_data->pm_suspend?"true":"false");
    }
#endif

#if defined(CONFIG_PM) && FTS_PATCH_COMERR_PM
    if ((ts_data->suspended) && (ts_data->pm_suspend)) {
        if (!wait_for_completion_timeout(
                &ts_data->pm_completion,
                msecs_to_jiffies(FTS_TIMEOUT_COMERR_PM))) {
            FTS_ERROR("Bus don't resume from pm(deep),timeout,skip irq");
            return IRQ_HANDLED;
        }
    }
#endif

    cpu_latency_qos_add_request(&ts_data->pm_qos_req_irq, 0);

    ts_data->intr_jiffies = jiffies;
    fts_prc_queue_work(ts_data);
    fts_irq_read_report(ts_data);
    if (ts_data->touch_analysis_support && ts_data->ta_flag) {
        ts_data->ta_flag = 0;
        if (ts_data->ta_buf && ts_data->ta_size)
            memcpy(ts_data->ta_buf, ts_data->touch_buf, ts_data->ta_size);
        wake_up_interruptible(&ts_data->ts_waitqueue);
    }
    // touch_irq_cpumask(0);
    cpu_latency_qos_remove_request(&ts_data->pm_qos_req_irq);

    if (ts_data->fwdbg_support) {
        fts_fwdbg_readdata(ts_data, ts_data->touch_buf);
    }
    return IRQ_HANDLED;
}

static int fts_irq_registration(struct fts_ts_data *ts_data)
{
    int ret = 0;
    struct fts_ts_platform_data *pdata = ts_data->pdata;

    ts_data->irq = gpio_to_irq(pdata->irq_gpio);
    pdata->irq_gpio_flags = IRQF_TRIGGER_FALLING | IRQF_ONESHOT;
    FTS_INFO("irq:%d, flag:%x", ts_data->irq, pdata->irq_gpio_flags);
    ret = request_threaded_irq(ts_data->irq, NULL, fts_irq_handler,
                               pdata->irq_gpio_flags,
                               "xiaomi_tp" FTS_DRIVER_NAME, ts_data);

    return ret;
}

#if FTS_PEN_EN
static int fts_input_pen_init(struct fts_ts_data *ts_data)
{
    int ret = 0;
    struct input_dev *pen_dev;
    struct fts_ts_platform_data *pdata = ts_data->pdata;

    FTS_VERBOSE("Enter");
    pen_dev = input_allocate_device();
    if (!pen_dev) {
        FTS_ERROR("allocate input_pen device memory failed");
        return -ENOMEM;
    }

    pen_dev->dev.parent = ts_data->dev;
    pen_dev->name = FTS_DRIVER_PEN_NAME;
    pen_dev->evbit[0] |= BIT_MASK(EV_KEY) | BIT_MASK(EV_ABS);
    __set_bit(ABS_X, pen_dev->absbit);
    __set_bit(ABS_Y, pen_dev->absbit);
    __set_bit(BTN_STYLUS, pen_dev->keybit);
    __set_bit(BTN_STYLUS2, pen_dev->keybit);
    __set_bit(BTN_TOUCH, pen_dev->keybit);
    __set_bit(BTN_TOOL_PEN, pen_dev->keybit);
    __set_bit(INPUT_PROP_DIRECT, pen_dev->propbit);
    input_set_abs_params(pen_dev, ABS_X, pdata->x_min, pdata->x_max, 0, 0);
    input_set_abs_params(pen_dev, ABS_Y, pdata->y_min, pdata->y_max, 0, 0);
    input_set_abs_params(pen_dev, ABS_PRESSURE, 0, 4096, 0, 0);
    input_set_abs_params(pen_dev, ABS_TILT_X, -9000, 9000, 0, 0);
    input_set_abs_params(pen_dev, ABS_TILT_Y, -9000, 9000, 0, 0);
    input_set_abs_params(pen_dev, ABS_Z, 0, 36000, 0, 0);

    ret = input_register_device(pen_dev);
    if (ret) {
        FTS_ERROR("Input device registration failed");
        input_free_device(pen_dev);
        pen_dev = NULL;
        return ret;
    }

    ts_data->pen_dev = pen_dev;
    ts_data->pen_etype = STYLUS_DEFAULT;
    FTS_VERBOSE("Exit");
    return 0;
}
#endif

static int fts_input_init(struct fts_ts_data *ts_data)
{
    int ret = 0;
    int key_num = 0;
    struct fts_ts_platform_data *pdata = ts_data->pdata;
    struct input_dev *input_dev;

    FTS_VERBOSE("Enter");
    input_dev = input_allocate_device();
    if (!input_dev) {
        FTS_ERROR("Failed to allocate memory for input device");
        return -ENOMEM;
    }

    /* Init and register Input device */
    input_dev->name = FTS_DRIVER_NAME;
    if (ts_data->bus_type == BUS_TYPE_I2C)
        input_dev->id.bustype = BUS_I2C;
    else
        input_dev->id.bustype = BUS_SPI;
    input_dev->dev.parent = ts_data->dev;

    input_set_drvdata(input_dev, ts_data);

    __set_bit(EV_SYN, input_dev->evbit);
    __set_bit(EV_ABS, input_dev->evbit);
    __set_bit(EV_KEY, input_dev->evbit);
    __set_bit(BTN_TOUCH, input_dev->keybit);
    __set_bit(BTN_TOOL_FINGER, input_dev->keybit);
    __set_bit(INPUT_PROP_DIRECT, input_dev->propbit);

    if (pdata->have_key) {
        FTS_INFO("set key capabilities");
        for (key_num = 0; key_num < pdata->key_number; key_num++)
            input_set_capability(input_dev, EV_KEY, pdata->keys[key_num]);
    }

#if FTS_MT_PROTOCOL_B_EN
    input_mt_init_slots(input_dev, pdata->max_touch_number, INPUT_MT_DIRECT);
#else
    input_set_abs_params(input_dev, ABS_MT_TRACKING_ID, 0, 0x0F, 0, 0);
#endif
    input_set_abs_params(input_dev, ABS_MT_POSITION_X, pdata->x_min, pdata->x_max, 0, 0);
    input_set_abs_params(input_dev, ABS_MT_POSITION_Y, pdata->y_min, pdata->y_max, 0, 0);
    input_set_abs_params(input_dev, ABS_MT_TOUCH_MAJOR, 0, 0xFF, 0, 0);
    input_set_abs_params(input_dev, ABS_MT_TOUCH_MINOR, 0, 0xFF, 0, 0);
#if FTS_REPORT_PRESSURE_EN
    input_set_abs_params(input_dev, ABS_MT_PRESSURE, 0, 0xFF, 0, 0);
#endif
    input_set_capability(input_dev, EV_KEY, KEY_WAKEUP);
    input_set_capability(input_dev, EV_KEY, KEY_GOTO);
#ifdef FTS_TOUCHSCREEN_FOD
    input_set_capability(input_dev, EV_KEY, BTN_INFO);
    input_set_abs_params(input_dev, ABS_MT_WIDTH_MAJOR, pdata->x_min, pdata->x_max - 1, 0, 0);
    input_set_abs_params(input_dev, ABS_MT_WIDTH_MINOR, pdata->x_min, pdata->x_max - 1, 0, 0);
#endif

    ret = input_register_device(input_dev);
    if (ret) {
        FTS_ERROR("Input device registration failed");
        input_set_drvdata(input_dev, NULL);
        input_free_device(input_dev);
        input_dev = NULL;
        return ret;
    }

#if FTS_PEN_EN
    ret = fts_input_pen_init(ts_data);
    if (ret) {
        FTS_ERROR("Input-pen device registration failed");
        input_set_drvdata(input_dev, NULL);
        input_free_device(input_dev);
        input_dev = NULL;
        return ret;
    }
#endif

    ts_data->input_dev = input_dev;
    FTS_VERBOSE("Exit");
    return 0;
}

static int fts_buffer_init(struct fts_ts_data *ts_data)
{
    ts_data->touch_buf = kzalloc(FTS_MAX_TOUCH_BUF, GFP_KERNEL);
    if (!ts_data->touch_buf) {
        FTS_ERROR("alloc touch buf memory failed");
        return -ENOMEM;
    }

    ts_data->touch_size = FTS_TOUCH_DATA_LEN_V2;


    ts_data->touch_analysis_support = 0;
    ts_data->ta_flag = 0;
    ts_data->ta_size = 0;

    return 0;
}

#if FTS_POWER_SOURCE_CUST_EN
/*****************************************************************************
 * Power Control
 *****************************************************************************/
#if FTS_PINCTRL_EN
static int fts_pinctrl_init(struct fts_ts_data *ts)
{
    int ret = 0;

    ts->pinctrl = devm_pinctrl_get(ts->dev);
    if (IS_ERR_OR_NULL(ts->pinctrl)) {
        FTS_ERROR("Failed to get pinctrl, please check dts");
        ret = PTR_ERR(ts->pinctrl);
        goto err_pinctrl_get;
    }

    ts->pins_active = pinctrl_lookup_state(ts->pinctrl, "pmx_ts_active");
    if (IS_ERR_OR_NULL(ts->pins_active)) {
        FTS_ERROR("Pin state[active] not found");
        ret = PTR_ERR(ts->pins_active);
        goto err_pinctrl_lookup;
    }

    ts->pins_suspend = pinctrl_lookup_state(ts->pinctrl, "pmx_ts_suspend");
    if (IS_ERR_OR_NULL(ts->pins_suspend)) {
        FTS_ERROR("Pin state[suspend] not found");
        ret = PTR_ERR(ts->pins_suspend);
        goto err_pinctrl_lookup;
    }

    ts->pins_release = pinctrl_lookup_state(ts->pinctrl, "pmx_ts_release");
    if (IS_ERR_OR_NULL(ts->pins_release)) {
        /* FTS_ERROR("Pin state[release] not found"); */
        ret = PTR_ERR(ts->pins_release);
        FTS_INFO("Pin state[release] not found %d, no need for pmx_ts_release", ret);
    }

    ts->pinctrl_state_spimode = pinctrl_lookup_state(ts->pinctrl, "pmx_gt_spi_mode");
    if (IS_ERR_OR_NULL(ts->pinctrl_state_spimode)) {
        ret = PTR_ERR(ts->pinctrl_state_spimode);
        /* FTS_ERROR("Can not lookup pinctrl_spi_mode pinstate %d\n", ret); */
        FTS_INFO("Can not lookup pinctrl_spi_mode pinstate %d, no need for pmx_ts_spi_mode", ret);
        /* goto err_pinctrl_lookup; */
    }
    ts->pinctrl_dvdd_enable = pinctrl_lookup_state(ts->pinctrl, "pmx_ts_dvdd_enable");
    if (IS_ERR_OR_NULL(ts->pinctrl_dvdd_enable)) {
        ret = PTR_ERR(ts->pinctrl_dvdd_enable);
        ts->pinctrl_dvdd_enable = NULL;
        /* FTS_ERROR("Can not lookup pmx_ts_dvdd_enable  pinstate %d\n", ret); */
        FTS_INFO("Can not lookup pmx_ts_dvdd_enable  pinstate %d, no need for pmx_ts_dvdd_enable", ret);
    }
    ts->pinctrl_dvdd_disable = pinctrl_lookup_state(ts->pinctrl, "pmx_ts_dvdd_disable");
    if (IS_ERR_OR_NULL(ts->pinctrl_dvdd_disable)) {
        ret = PTR_ERR(ts->pinctrl_dvdd_disable);
        ts->pinctrl_dvdd_disable = NULL;
        /* FTS_ERROR("Can not lookup pmx_ts_dvdd_disable pinstate %d\n", ret); */
        FTS_INFO("Can not lookup pmx_ts_dvdd_disable pinstate %d, no need for pmx_ts_dvdd_disable", ret);
    }

    ts->pinctrl_cs_gpio_mode = pinctrl_lookup_state(ts->pinctrl, "pmx_gt_cs_gpio_mode");
    if (IS_ERR_OR_NULL(ts->pinctrl_cs_gpio_mode)) {
        ret = PTR_ERR(ts->pinctrl_cs_gpio_mode);
        ts->pinctrl_cs_gpio_mode = NULL;
        /* FTS_ERROR("Can not lookup pmx_gt_cs_gpio_mode pinstate %d\n", ret); */
        FTS_INFO("Can not lookup pmx_gt_cs_gpio_mode pinstate %d, no need for pmx_gt_cs_gpio_mode", ret);
    }

    ts->pinctrl_cs_spi_mode = pinctrl_lookup_state(ts->pinctrl, "pmx_gt_cs_spi_mode");
    if (IS_ERR_OR_NULL(ts->pinctrl_cs_spi_mode)) {
        ret = PTR_ERR(ts->pinctrl_cs_spi_mode);
        ts->pinctrl_cs_spi_mode = NULL;
        /* FTS_ERROR("Can not lookup pmx_gt_cs_spi_mode pinstate %d\n", ret); */
        FTS_INFO("Can not lookup pmx_gt_cs_spi_mode pinstate %d, no need for pmx_gt_cs_spi_mode", ret);
    }

    return 0;
err_pinctrl_lookup:
    if (ts->pinctrl) {
        devm_pinctrl_put(ts->pinctrl);
    }
err_pinctrl_get:
    ts->pinctrl = NULL;
    ts->pins_release = NULL;
    ts->pins_suspend = NULL;
    ts->pins_active = NULL;
    ts->pinctrl_state_spimode = NULL;
    ts->pinctrl_dvdd_enable = NULL;
    ts->pinctrl_dvdd_disable = NULL;
    return ret;
}

static int fts_pinctrl_select_normal(struct fts_ts_data *ts)
{
    int ret = 0;

    if (ts->pinctrl && ts->pins_active) {
        ret = pinctrl_select_state(ts->pinctrl, ts->pins_active);
        if (ret < 0) {
            FTS_ERROR("Set normal pin state error:%d", ret);
        }
    }

    return ret;
}

static int fts_pinctrl_select_release(struct fts_ts_data *ts)
{
    int ret = 0;

    if (ts->pinctrl) {
        if (IS_ERR_OR_NULL(ts->pins_release)) {
            devm_pinctrl_put(ts->pinctrl);
            ts->pinctrl = NULL;
        } else {
            ret = pinctrl_select_state(ts->pinctrl, ts->pins_release);
            if (ret < 0)
                FTS_ERROR("Set gesture pin state error:%d", ret);
        }
    }

    return ret;
}

static int fts_pinctrl_select_spimode(struct fts_ts_data *ts)
{
    int ret = 0;
    if (ts->pinctrl) {
        if (IS_ERR_OR_NULL(ts->pinctrl_state_spimode)) {
            devm_pinctrl_put(ts->pinctrl);
            ts->pinctrl = NULL;
        } else {
            ret = pinctrl_select_state(ts->pinctrl, ts->pinctrl_state_spimode);
            if (ret < 0)
                FTS_ERROR("Set gesture pin state error:%d", ret);
        }
    }
    return ret;
}

#endif /* FTS_PINCTRL_EN */

static int fts_power_source_ctrl_simplify(struct fts_ts_data *ts_data, int enable)
{
    int ret = 0;
    FTS_VERBOSE("Enter");
    if (enable) {
        if (ts_data->power_disabled) {
            if (!IS_ERR_OR_NULL(ts_data->avdd)) {
                ret = regulator_enable(ts_data->avdd);
                if (ret) {
                    FTS_ERROR("enable avdd regulator failed,ret=%d", ret);
                }
            }
            if (ts_data->pdata->avdd_gpio > 0) {
                gpio_direction_output(ts_data->pdata->avdd_gpio, 1);
            }
            if (!IS_ERR_OR_NULL(ts_data->iovdd)) {
                ret = regulator_enable(ts_data->iovdd);
                if (ret) {
                    FTS_ERROR("enable iovdd regulator failed,ret=%d", ret);
                } else {
                    FTS_INFO("successs to enable iovdd\n");
                }
            } else
                FTS_ERROR("failed to get iovdd regulator\n");

            ts_data->power_disabled = false;
        }
    } else {
        if (!ts_data->power_disabled) {
            if (!IS_ERR_OR_NULL(ts_data->iovdd)) {
                ret = regulator_disable(ts_data->iovdd);
                if (ret) {
                    FTS_ERROR("disable iovdd regulator failed,ret=%d", ret);
                } else {
                    FTS_INFO("%s: successs to disable iovdd\n", __func__);
                }
            }
            if (!IS_ERR_OR_NULL(ts_data->avdd)) {
                ret = regulator_disable(ts_data->avdd);
                if (ret) {
                    FTS_ERROR("disable avdd regulator failed,ret=%d", ret);
                } else {
                    FTS_INFO("successs to disable avdd\n");
                }
            }
            if (ts_data->pdata->avdd_gpio > 0) {
                gpio_direction_output(ts_data->pdata->avdd_gpio, 0);
                FTS_INFO("disable avdd gpio");
            }
            ts_data->power_disabled = true;
        }
    }
    FTS_VERBOSE("Exit");
    return ret;
}


static int fts_power_source_ctrl(struct fts_ts_data *ts_data, int enable)
{
    int ret = 0;
    FTS_VERBOSE("Enter");
    if (enable) {
        if (ts_data->power_disabled) {
            FTS_INFO("regulator enable !");
            gpio_direction_output(ts_data->pdata->reset_gpio, 0);
            usleep_range(2000, 2100);

            fts_power_source_ctrl_simplify(ts_data, ENABLE);
            usleep_range(500, 510);
            // for cs spi mode
            if (ts_data->pinctrl && ts_data->pinctrl_cs_spi_mode) {
                ret = pinctrl_select_state(ts_data->pinctrl, ts_data->pinctrl_cs_spi_mode);
                if (ret < 0) {
                    FTS_ERROR("Set pinctrl_cs_spi_mode error:%d", ret);
                } else {
                    FTS_INFO("Set pinctrl_cs_spi_mode sucesses.");
                }
            }

        }
    } else {
        //for Preventing AVDD overvoltage during RST low
        if (!ts_data->power_disabled) {
            FTS_INFO("regulator disable !");
            gpio_direction_output(ts_data->pdata->reset_gpio, 0);
            usleep_range(2000, 2100);

            // for cs gpio mode
            if (ts_data->pinctrl && ts_data->pinctrl_cs_gpio_mode) {
                ret = pinctrl_select_state(ts_data->pinctrl, ts_data->pinctrl_cs_gpio_mode);
                if (ret < 0) {
                    FTS_ERROR("Set pinctrl_cs_gpio_mode error:%d", ret);
                } else {
                    FTS_INFO("Set pinctrl_cs_gpio_mode sucesses.");
                }
            }

            fts_power_source_ctrl_simplify(ts_data, DISABLE);
        }
    }
    FTS_VERBOSE("Exit");
    return ret;
}

/*****************************************************************************
 * Name: fts_power_source_init
 * Brief: Init regulator power:vdd/vcc_io(if have), generally, no vcc_io
 *        vdd---->vdd-supply in dts, kernel will auto add "-supply" to parse
 *        Must be call after fts_gpio_configure() execute,because this function
 *        will operate reset-gpio which request gpio in fts_gpio_configure()
 * Input:
 * Output:
 * Return: return 0 if init power successfully, otherwise return error code
 *****************************************************************************/
static int fts_power_source_init(struct fts_ts_data *ts_data)
{
    int ret = 0;

    FTS_VERBOSE("Enter");
    ts_data->avdd = regulator_get(ts_data->dev, "avdd");
    if (IS_ERR_OR_NULL(ts_data->avdd)) {
        ret = PTR_ERR(ts_data->avdd);
        FTS_ERROR("get avdd regulator failed,ret=%d", ret);
        return ret;
    }

    if (regulator_count_voltages(ts_data->avdd) > 0) {
        ret = regulator_set_voltage(ts_data->avdd, FTS_VTG_MIN_UV,
                                    FTS_VTG_MAX_UV);
        if (ret) {
            FTS_ERROR("avdd regulator set_vtg failed ret=%d", ret);
            regulator_put(ts_data->avdd);
            return ret;
        }
    }

    ts_data->iovdd = regulator_get(ts_data->dev, "iovdd");
    if (!IS_ERR_OR_NULL(ts_data->iovdd)) {
        if (regulator_count_voltages(ts_data->iovdd) > 0) {
            ret = regulator_set_voltage(ts_data->iovdd,
                                        FTS_I2C_VTG_MIN_UV,
                                        FTS_I2C_VTG_MAX_UV);
            if (ret) {
                FTS_ERROR("iovdd regulator set_vtg failed,ret=%d", ret);
                regulator_put(ts_data->iovdd);
            }
        }
    }
#if FTS_PINCTRL_EN
    fts_pinctrl_init(ts_data);
#endif

    ts_data->power_disabled = true;
    ret = fts_power_source_ctrl(ts_data, ENABLE);
    if (ret) {
        FTS_ERROR("failed power on");
    }
    //must after power on because of 1p8 will be pulled up by cs
#if FTS_PINCTRL_EN
    fts_pinctrl_select_normal(ts_data);
    fts_pinctrl_select_spimode(ts_data);
#endif

    FTS_VERBOSE("Exit");
    return ret;
}

static int fts_power_source_exit(struct fts_ts_data *ts_data, bool force)
{
#if FTS_PINCTRL_EN
    fts_pinctrl_select_release(ts_data);
#endif

    if (force)
        fts_power_source_ctrl(ts_data, DISABLE);
    else
        fts_power_source_ctrl_simplify(ts_data, DISABLE);

    if (!IS_ERR_OR_NULL(ts_data->avdd)) {
        if (regulator_count_voltages(ts_data->avdd) > 0)
            regulator_set_voltage(ts_data->avdd, 0, FTS_VTG_MAX_UV);
        regulator_put(ts_data->avdd);
    }

    if (!IS_ERR_OR_NULL(ts_data->iovdd)) {
        if (regulator_count_voltages(ts_data->iovdd) > 0)
            regulator_set_voltage(ts_data->iovdd, 0, FTS_I2C_VTG_MAX_UV);
        regulator_put(ts_data->iovdd);
    }

    return 0;
}

#endif /* FTS_POWER_SOURCE_CUST_EN */

static int fts_gpio_configure(struct fts_ts_data *data)
{
    int ret = 0;

    FTS_VERBOSE("Enter");
    /* request irq gpio */
    if (gpio_is_valid(data->pdata->irq_gpio)) {
        ret = gpio_request(data->pdata->irq_gpio, "fts_irq_gpio");
        if (ret) {
            FTS_ERROR("[GPIO]irq gpio request failed");
            goto err_irq_gpio_req;
        }

        ret = gpio_direction_input(data->pdata->irq_gpio);
        if (ret) {
            FTS_ERROR("[GPIO]set_direction for irq gpio failed");
            goto err_irq_gpio_dir;
        }
    }

    /* request reset gpio */
    if (gpio_is_valid(data->pdata->reset_gpio)) {
        ret = gpio_request(data->pdata->reset_gpio, "fts_reset_gpio");
        if (ret) {
            FTS_ERROR("[GPIO]reset gpio request failed");
            goto err_irq_gpio_dir;
        }

        /*
        ret = gpio_direction_output(data->pdata->reset_gpio, 1);
        if (ret) {
            FTS_ERROR("[GPIO]set_direction for reset gpio failed");
            goto err_reset_gpio_dir;
        }*/

    }

#if defined (CONFIG_PRODUCT_DEGAS)
    /* request avdd gpio */
    if (gpio_is_valid(data->pdata->avdd_gpio)) {
        ret = gpio_request(data->pdata->avdd_gpio, "fts_avdd_gpio");
        if (ret) {
            FTS_ERROR("[GPIO]avdd gpio request failed");
            goto err_reset_gpio_dir;
        }
    }
#endif

    FTS_VERBOSE("Exit");
    return 0;

#if defined (CONFIG_PRODUCT_DEGAS)
err_reset_gpio_dir:
    if (gpio_is_valid(data->pdata->reset_gpio))
        gpio_free(data->pdata->reset_gpio);
#endif
err_irq_gpio_dir:
    if (gpio_is_valid(data->pdata->irq_gpio))
        gpio_free(data->pdata->irq_gpio);
err_irq_gpio_req:
    FTS_VERBOSE("Exit");
    return ret;
}

static int fts_bus_init(struct fts_ts_data *ts_data)
{
    FTS_FUNC_ENTER();
    ts_data->bus_tx_buf = kzalloc(FTS_MAX_BUS_BUF, GFP_KERNEL);
    if (NULL == ts_data->bus_tx_buf) {
        FTS_ERROR("failed to allocate memory for bus_tx_buf");
        return -ENOMEM;
    }

    ts_data->bus_rx_buf = kzalloc(FTS_MAX_BUS_BUF, GFP_KERNEL);
    if (NULL == ts_data->bus_rx_buf) {
        FTS_ERROR("failed to allocate memory for bus_rx_buf");
        kfree(ts_data->bus_tx_buf);
        ts_data->bus_tx_buf = NULL;
        return -ENOMEM;
    }

    FTS_FUNC_EXIT();
    return 0;
}

static int fts_get_dt_coords(struct device *dev, char *name,
                             struct fts_ts_platform_data *pdata)
{
    int ret = 0;
    u32 coords[FTS_COORDS_ARR_SIZE] = { 0 };
    struct property *prop;
    struct device_node *np = dev->of_node;
    int coords_size;

    prop = of_find_property(np, name, NULL);
    if (!prop)
        return -EINVAL;
    if (!prop->value)
        return -ENODATA;

    coords_size = prop->length / sizeof(u32);
    if (coords_size != FTS_COORDS_ARR_SIZE) {
        FTS_ERROR("invalid:%s, size:%d", name, coords_size);
        return -EINVAL;
    }

    ret = of_property_read_u32_array(np, name, coords, coords_size);
    if (ret < 0) {
        FTS_ERROR("Unable to read %s, please check dts", name);
        pdata->x_min = FTS_X_MIN_DISPLAY_DEFAULT;
        pdata->y_min = FTS_Y_MIN_DISPLAY_DEFAULT;
        pdata->x_max = FTS_X_MAX_DISPLAY_DEFAULT;
        pdata->y_max = FTS_Y_MAX_DISPLAY_DEFAULT;
        return -ENODATA;
    } else {
        pdata->x_min = coords[0];
        pdata->y_min = coords[1];
        pdata->x_max = coords[2];
        pdata->y_max = coords[3];
    }

    FTS_INFO("display x(%d %d) y(%d %d)", pdata->x_min, pdata->x_max,
             pdata->y_min, pdata->y_max);
    return 0;
}

static int fts_parse_dt(struct device *dev, struct fts_ts_platform_data *pdata)
{
    int ret = 0;
    struct device_node *np = dev->of_node;
    u32 temp_val = 0;
#if defined (CONFIG_PRODUCT_DEGAS)
    const char *name_tmp;
#endif
    FTS_VERBOSE("Enter");

    ret = fts_get_dt_coords(dev, "focaltech,display-coords", pdata);
    if (ret < 0)
        FTS_ERROR("Unable to get display-coords");

    /* key */
    pdata->have_key = of_property_read_bool(np, "focaltech,have-key");
    if (pdata->have_key) {
        ret = of_property_read_u32(np, "focaltech,key-number", &pdata->key_number);
        if (ret < 0) {
            FTS_ERROR("Key number undefined!");
            pdata->key_number = 0;
        }

        if (pdata->key_number > FTS_MAX_KEYS)
            pdata->key_number = FTS_MAX_KEYS;

        if (pdata->key_number > 0) {
            ret = of_property_read_u32_array(np, "focaltech,keys",
                                             pdata->keys, pdata->key_number);
            if (ret < 0)
                FTS_ERROR("Keys undefined!");

            ret = of_property_read_u32_array(np, "focaltech,key-x-coords",
                                             pdata->key_x_coords,
                                             pdata->key_number);
            if (ret < 0)
                FTS_ERROR("Key X Coords undefined!");

            ret = of_property_read_u32_array(np, "focaltech,key-y-coords",
                                             pdata->key_y_coords,
                                             pdata->key_number);
            if (ret < 0)
                FTS_ERROR("Key Y Coords undefined!");
        }

        FTS_INFO("VK Number:%d, key:(%d,%d,%d), "
                 "coords:(%d,%d),(%d,%d),(%d,%d)",
                 pdata->key_number,
                 pdata->keys[0], pdata->keys[1], pdata->keys[2],
                 pdata->key_x_coords[0], pdata->key_y_coords[0],
                 pdata->key_x_coords[1], pdata->key_y_coords[1],
                 pdata->key_x_coords[2], pdata->key_y_coords[2]);
    }

    /* reset, irq gpio info */
    pdata->reset_gpio = of_get_named_gpio(np, "focaltech,reset-gpio",
                                          0);
    if (pdata->reset_gpio < 0)
        FTS_ERROR("Unable to get reset_gpio");

    pdata->irq_gpio = of_get_named_gpio(np, "focaltech,irq-gpio",
                                        0);
    if (pdata->irq_gpio < 0)
        FTS_ERROR("Unable to get irq_gpio");

#if defined (CONFIG_PRODUCT_DEGAS)
    //与goodix共用avdd电源
    ret = of_get_named_gpio(np, "goodix,avdd-gpio", 0);
    if (ret < 0) {
        FTS_ERROR("can't find avdd-gpio, use other power supply");
        pdata->avdd_gpio = 0;
    } else {
        FTS_INFO("get avdd-gpio[%d] from dt", ret);
        pdata->avdd_gpio = ret;
    }

    memset(pdata->avdd_name, 0, sizeof(pdata->avdd_name));
    ret = of_property_read_string(np, "focaltech,avdd-name", &name_tmp);
    if (!ret) {
        FTS_INFO("avdd name from dt: %s", name_tmp);
        if (strlen(name_tmp) < sizeof(pdata->avdd_name))
            strncpy(pdata->avdd_name, name_tmp, sizeof(pdata->avdd_name));
        else
            FTS_INFO("invalied avdd name length: %ld > %ld", strlen(name_tmp),
                     sizeof(pdata->avdd_name));
    }

    memset(pdata->iovdd_name, 0, sizeof(pdata->iovdd_name));
    ret = of_property_read_string(np, "focaltech,iovdd-name", &name_tmp);
    if (!ret) {
        FTS_INFO("iovdd name from dt: %s", name_tmp);
        if (strlen(name_tmp) < sizeof(pdata->iovdd_name))
            strncpy(pdata->iovdd_name, name_tmp, sizeof(pdata->iovdd_name));
        else
            FTS_INFO("invalied iovdd name length: %ld > %ld", strlen(name_tmp),
                     sizeof(pdata->iovdd_name));
    }
#endif

    ret = of_property_read_u32(np, "focaltech,super-resolution-factors", &temp_val);
    if (ret < 0) {
        FTS_ERROR("Unable to get super-resolution-factors, please use default");
        pdata->super_resolution_factors = 1;
    } else
        pdata->super_resolution_factors = temp_val;

    ret = of_property_read_u32(np, "focaltech,max-touch-number", &temp_val);
    if (ret < 0) {
        FTS_ERROR("Unable to get max-touch-number, please check dts");
        pdata->max_touch_number = FTS_MAX_POINTS_SUPPORT;
    } else {
        if (temp_val < 2)
            pdata->max_touch_number = 2; /* max_touch_number must >= 2 */
        else if (temp_val > FTS_MAX_POINTS_SUPPORT)
            pdata->max_touch_number = FTS_MAX_POINTS_SUPPORT;
        else
            pdata->max_touch_number = temp_val;
    }

    FTS_DEBUG("max touch number:%d, irq gpio:%d, reset gpio:%d",
              pdata->max_touch_number, pdata->irq_gpio, pdata->reset_gpio);


#ifdef FTS_XIAOMI_TOUCHFEATURE
    ret = of_property_read_u32_array(np, "focaltech,touch-def-array",
                                     pdata->touch_def_array, 4);
    if (ret < 0) {
        FTS_ERROR("Unable to get touch default array, please check dts");
        return ret;
    }
    ret = of_property_read_u32_array(np, "focaltech,touch-range-array",
                                     pdata->touch_range_array, 5);
    if (ret < 0) {
        FTS_ERROR("Unable to get touch range array, please check dts");
        return ret;
    }
    ret = of_property_read_u32_array(np, "focaltech,touch-expert-array",
                                     pdata->touch_expert_array, 4 * EXPERT_ARRAY_SIZE);
    if (ret < 0) {
        FTS_ERROR("Unable to get touch expert array, please check dts");
        return ret;
    }
#endif

    FTS_VERBOSE("Exit");
    return 0;
}

static void fts_ic_switch_mode(u8 gesture_type)
{
    struct fts_ts_data *ts_data = fts_data;

    if (gesture_type < 0)
        FTS_ERROR("get gesture type error!");

    if (ts_data->gesture_status != gesture_type) {
        FTS_INFO("gesture type changed from 0x%x to 0x%x", ts_data->gesture_status, gesture_type);
        ts_data->gesture_status = gesture_type;
        fts_update_gesture_state(ts_data, gesture_type);

        if (!ts_data->suspended) {
            FTS_INFO("tp is in resume state, wait suspend to send cmd.");
            return;
        }
        if (ts_data->finger_in_fod) {
            FTS_INFO("fod pressed, skip set gesture mode");
            return;
        }
        if (ts_data->gesture_support) {
            if (!ts_data->poweroff_on_sleep) {
                fts_fod_status_recovery(ts_data);
                fts_gesture_recovery(ts_data);
            } else {
                fts_recover_gesture_from_sleep(ts_data);
                ts_data->poweroff_on_sleep = false;
            }
        } else {
            //THP方案 CF 寄存器
            //[bit0]=1: FW FOD 跑在手势模式，[bit0]=0: FW FOD 跑在亮屏模式
            //[bit1]=1: FOD 使能，[bit1]=0: FOD 关闭
            FTS_INFO("gesture disabled (nonui enter), gesture_type=0x%x, suspended=%d, debug_mode=0x%x",
                     gesture_type, ts_data->suspended, ts_data->debug_mode);
            fts_fod_reg_write((u8)(FTS_REG_GESTURE_FOD_ON | FTS_REG_FOD_GEST_STATE), false);
            fts_write_reg(SET_DOUBLE_AND_SINGLE_CLICK_EN_TYPE, 0);
            fts_release_all_finger();
#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
            {
                u8 reg_d1, reg_cf, reg_e7;
                fts_read_reg(SET_DOUBLE_AND_SINGLE_CLICK_EN_TYPE, &reg_d1);
                fts_read_reg(SET_FOD_EN_TYPE, &reg_cf);
                fts_read_reg(0xE7, &reg_e7);
                FTS_INFO("nonui enter done: D1=0x%x, CF(0xCF)=0x%x, E7=0x%x",
                         reg_d1, reg_cf, reg_e7);
            }
#endif
        }
    }
}

static void fts_game_mode_update(long mode_update_flag, int mode_value[Touch_Mode_NUM])
{
    int mode = 0;
    s32 temp_value = 0;

    if (!mode_update_flag) {
        FTS_INFO("no need update mode value");
        return;
    }

#ifdef TOUCH_THP_SUPPORT
    if (fts_data->enable_touch_raw) {
        temp_value = mode_value[Touch_Game_Mode];
        if (fts_thp_ic_write_interfaces(SET_GAME_MODE_EN_TYPE, &temp_value, 1) < 0)
            FTS_ERROR("failed to send game mode: %d", temp_value);
        FTS_INFO("game mode status: %s", temp_value ? "ON" : "OFF");
        // touch_irq_boost_switch(0, !!temp_value);
        temp_value = fts_data->report_rate_status;
        //先使能游戏模式再重新切换报点率
        fts_thp_ic_write_interfaces(SET_REPORT_RATE_TYPE, &temp_value, 2);
        return;
    }
#endif

    fts_data->is_expert_mode = mode_update_flag & (1 << Touch_Expert_Mode);
    if (fts_data->is_expert_mode)
        FTS_INFO("Enter Mode:Expert_Mode");

    if (mode_value[Touch_Game_Mode] == 1) {
        FTS_INFO("Mode:Game_Mode  Game_Mode_status = 1");
        /* Enable instantaneous sampling */
        fts_switch_report_rate(fts_data, true); /* Touch_Super_Report */
    } else {
        fts_switch_report_rate(fts_data, false); /* Touch_Super_Report */
    }

    for (mode = 0; mode <= Touch_Panel_Orientation; mode++) {
        touch_mode[mode][SET_CUR_VALUE] = mode_value[mode];

        if (touch_mode[mode][SET_CUR_VALUE] > touch_mode[mode][GET_MAX_VALUE]) {
            touch_mode[mode][SET_CUR_VALUE] = touch_mode[mode][GET_MAX_VALUE];
        } else if (touch_mode[mode][SET_CUR_VALUE] < touch_mode[mode][GET_MIN_VALUE]) {
            touch_mode[mode][SET_CUR_VALUE] = touch_mode[mode][GET_MIN_VALUE];
        }
    }

    fts_update_touchmode_data(fts_data);
}

/* Functional encapsulation start */
int fts_charger_on(struct fts_ts_data *ts_data, int charger_state)
{
    int ret = 0;

    if (IS_ERR_OR_NULL(ts_data))
        return -EINVAL;

    FTS_INFO("charger state:%d", charger_state);
    ret = fts_write_reg(FTS_REG_CHARGER_MODE_EN, (u8)charger_state);
    if (ret < 0) {
        FTS_ERROR("failed to set power supply status:%d", fts_data->charger_status);
    } else {
        FTS_DEBUG("success to set power supply status:%d", fts_data->charger_status);
    }

    return ret;
}

int fts_palm_on(struct fts_ts_data *ts_data, bool on)
{
    int ret = 0;

    if (IS_ERR_OR_NULL(ts_data))
        return -EINVAL;

    ret = fts_write_reg(FTS_PALM_EN, on ? FTS_PALM_ON : FTS_PALM_OFF);
    if (ret < 0)
        FTS_ERROR("Set palm sensor switch failed!\n");
    else
        FTS_INFO("Set palm sensor switch: %d\n", on);

    return ret;
}
/* Functional encapsulation end */

/**
 * @brief Write charging state to Touch IC 0x8B register
 * state: 0=not charging, 3=wired charging, 5=wireless charging
 */
static void fts_set_charge_state(int state)
{
    if (fts_data == NULL)
        return;
#if defined(CONFIG_PM) && FTS_PATCH_COMERR_PM
    if (fts_data->pm_suspend) {
        FTS_ERROR("TP is in suspend mode, don't set usb status!");
        return;
    }
#endif

    pm_stay_awake(fts_data->dev);
    fts_data->charger_status = state;
    fts_charger_on(fts_data, state);
    pm_relax(fts_data->dev);
}

#ifdef FTS_TOUCHSCREEN_FOD
static void fts_xiaomi_touch_fod_test(int value)
{
    struct input_dev *input_dev = fts_data->input_dev;

    if (value) {
        input_report_key(input_dev, BTN_INFO, 1);
        update_fod_press_status(1);
        /* mi_disp_set_fod_queue_work(1, true); */
        input_sync(input_dev);
        input_mt_slot(input_dev, 0);
        input_mt_report_slot_state(input_dev, MT_TOOL_FINGER, 1);
        input_report_key(input_dev, BTN_TOUCH, 1);
        input_report_key(input_dev, BTN_TOOL_FINGER, 1);
        input_report_abs(input_dev, ABS_MT_TRACKING_ID, 0);
        input_report_abs(input_dev, ABS_MT_TOUCH_MINOR, 1);
        input_report_abs(input_dev, ABS_MT_POSITION_X, 9744);
        input_report_abs(input_dev, ABS_MT_POSITION_Y, 38992);
        input_sync(input_dev);
    } else {
        input_mt_slot(input_dev, 0);
        input_report_abs(input_dev, ABS_MT_TOUCH_MINOR, 0);
        input_mt_report_slot_state(input_dev, MT_TOOL_FINGER, 0);
        input_report_abs(input_dev, ABS_MT_TRACKING_ID, -1);
        input_report_key(input_dev, BTN_INFO, 0);
        update_fod_press_status(0);
        /* mi_disp_set_fod_queue_work(0, true); */
        input_sync(input_dev);
    }
}


#endif

#ifdef FTS_XIAOMI_TOUCHFEATURE

hardware_operation_t hardware_operation;
hardware_param_t hardware_param;


static void fts_update_gesture_state(struct fts_ts_data *ts_data, u8 value)
{
    mutex_lock(&ts_data->input_dev->mutex);
    if (value & GESTURE_SINGLETAP_EVENT)
        ts_data->gesture_cmd |= (1 << FTS_GESTURE_AOD);
    else
        ts_data->gesture_cmd &= ~(1 << FTS_GESTURE_AOD);
    if (value & GESTURE_DOUBLETAP_EVENT)
        ts_data->gesture_cmd |= (1 << FTS_GESTURE_DOUBLETAP);
    else
        ts_data->gesture_cmd &= ~(1 << FTS_GESTURE_DOUBLETAP);

    FTS_INFO("AOD: %d, DoubleClick: %d, Fod: %d ", (value & GESTURE_SINGLETAP_EVENT) >> 1,
             (value & GESTURE_DOUBLETAP_EVENT) >> 2,
             value & GESTURE_LONGPRESS_EVENT);
    FTS_INFO("gesture state:0x%02X, write cmd:0x%02X", ts_data->gesture_status, ts_data->gesture_cmd);
    ts_data->gesture_support = (ts_data->gesture_status != 0) ? ENABLE : DISABLE;
    mutex_unlock(&ts_data->input_dev->mutex);
}

static void fts_restore_mode_value(int mode, int value_type)
{
    touch_mode[mode][SET_CUR_VALUE] = touch_mode[mode][value_type];
}

static void fts_restore_normal_mode(void)
{
    int i;
    for (i = 0; i <= Touch_Panel_Orientation; i++) {
        if (i != Touch_Panel_Orientation)
            fts_restore_mode_value(i, GET_DEF_VALUE);
    }
}

static void fts_config_game_mode_cmd(struct fts_ts_data *ts_data, u8 *cmd, bool is_expert_mode)
{
    int temp_value;
    struct fts_ts_platform_data *pdata = ts_data->pdata;
    temp_value = touch_mode[Touch_Game_Mode][SET_CUR_VALUE];
    cmd[1] = (u8)(temp_value);
    temp_value = touch_mode[Touch_Active_MODE][SET_CUR_VALUE];
    cmd[2] = (u8)(temp_value ? 30 : 3);
    if (is_expert_mode) {
        temp_value = touch_mode[Touch_Expert_Mode][SET_CUR_VALUE];
        if (temp_value < 1) {
            FTS_ERROR("expert mode value %d invalid", temp_value);
            return;
        }
        cmd[3] = (u8)(*(pdata->touch_expert_array + (temp_value - 1) * 4));
        cmd[4] = (u8)(*(pdata->touch_expert_array + (temp_value - 1) * 4 + 1));
        cmd[5] = (u8)(*(pdata->touch_expert_array + (temp_value - 1) * 4 + 2));
        cmd[6] = (u8)(*(pdata->touch_expert_array + (temp_value - 1) * 4 + 3));
    } else {
        temp_value = touch_mode[Touch_Tolerance][SET_CUR_VALUE];
        if (temp_value < 1) {
            FTS_ERROR("tolerance value %d invalid", temp_value);
            return;
        }
        cmd[3] = (u8)(*(pdata->touch_range_array + temp_value - 1));
        temp_value = touch_mode[Touch_UP_THRESHOLD][SET_CUR_VALUE];
        if (temp_value < 1) {
            FTS_ERROR("up threshold value %d invalid", temp_value);
            return;
        }
        cmd[4] = (u8)(*(pdata->touch_range_array + temp_value - 1));
        temp_value = touch_mode[Touch_Aim_Sensitivity][SET_CUR_VALUE];
        if (temp_value < 1) {
            FTS_ERROR("aim sensitivity value %d invalid", temp_value);
            return;
        }
        cmd[5] = (u8)(*(pdata->touch_range_array + temp_value - 1));
        temp_value = touch_mode[Touch_Tap_Stability][SET_CUR_VALUE];
        if (temp_value < 1) {
            FTS_ERROR("tap stability value %d invalid", temp_value);
            return;
        }
        cmd[6] = (u8)(*(pdata->touch_range_array + temp_value - 1));
    }
}

/* write reg with touch_mode */
static void fts_update_touchmode_data(struct fts_ts_data *ts_data)
{
    int ret = 0;
    int mode = 0;
    u8 mode_set_value = 0;
    u8 mode_addr = 0;
    bool game_mode_state_change = false;
    u8 cmd[7] = {0xC1, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
#if defined(CONFIG_PM) && FTS_PATCH_COMERR_PM
    if (ts_data && ts_data->pm_suspend) {
        FTS_ERROR("SYSTEM is in suspend mode, don't set touch mode data");
        return;
    }
#endif
    if (ts_data->enable_touch_raw)
        return;

    pm_stay_awake(ts_data->dev);
    mutex_lock(&ts_data->cmd_update_mutex);
    fts_config_game_mode_cmd(ts_data, cmd, ts_data->is_expert_mode);
    /* write reg for expert_mode */
    ret = fts_write(cmd, sizeof(cmd));
    if (ret < 0) {
        FTS_ERROR("write game mode parameter failed\n");
    } else {
        FTS_INFO("update game mode cmd: %02X,%02X,%02X,%02X,%02X,%02X,%02X",
                 cmd[0], cmd[1], cmd[2], cmd[3], cmd[4], cmd[5], cmd[6]);
        for (mode = Touch_Game_Mode; mode <= Touch_Expert_Mode; mode++) {
            if (mode == Touch_Game_Mode &&
                (touch_mode[mode][GET_CUR_VALUE] != touch_mode[mode][SET_CUR_VALUE])) {
                game_mode_state_change = true;
                fts_data->gamemode_enabled = touch_mode[mode][SET_CUR_VALUE];
            }
            touch_mode[mode][GET_CUR_VALUE] = touch_mode[mode][SET_CUR_VALUE];
        }
    }
    mode = Touch_Panel_Orientation;
    mode_set_value = touch_mode[mode][SET_CUR_VALUE];
    if (mode_set_value != touch_mode[mode][GET_CUR_VALUE] ||
        game_mode_state_change) {
        mode_addr = FTS_REG_ORIENTATION;
        game_mode_state_change = false;
        if (mode_set_value == PANEL_ORIENTATION_DEGREE_0 ||
            mode_set_value == PANEL_ORIENTATION_DEGREE_180) {
            mode_set_value = ORIENTATION_0_OR_180;
        } else if (mode_set_value == PANEL_ORIENTATION_DEGREE_90) {
            mode_set_value = fts_data->gamemode_enabled ?
                             GAME_ORIENTATION_90 : NORMAL_ORIENTATION_90;
        } else if (mode_set_value == PANEL_ORIENTATION_DEGREE_270) {
            mode_set_value = fts_data->gamemode_enabled ?
                             GAME_ORIENTATION_270 : NORMAL_ORIENTATION_270;
        }
        ret = fts_write_reg(mode_addr, mode_set_value);
        if (ret < 0) {
            FTS_ERROR("write touch mode:%d reg failed", mode);
        } else {
            FTS_INFO("write touch mode:%d, value: %d, addr:0x%02X",
                     mode, mode_set_value, mode_addr);
            touch_mode[mode][GET_CUR_VALUE] = touch_mode[mode][SET_CUR_VALUE];
        }
    }
    mode = Touch_Edge_Filter;
    mode_set_value = touch_mode[mode][SET_CUR_VALUE];
    if (mode_set_value != touch_mode[mode][GET_CUR_VALUE]) {
        mode_addr = FTS_REG_EDGE_FILTER_LEVEL;
        ret = fts_write_reg(mode_addr, mode_set_value);
        if (ret < 0) {
            FTS_ERROR("write touch mode:%d reg failed", mode);
        } else {
            FTS_INFO("write touch mode:%d, value: %d, addr:0x%02X",
                     mode, mode_set_value, mode_addr);
            touch_mode[mode][GET_CUR_VALUE] = touch_mode[mode][SET_CUR_VALUE];
        }
    }
    mutex_unlock(&ts_data->cmd_update_mutex);
    pm_relax(ts_data->dev);
}

static void fts_set_fod_downup(struct fts_ts_data *ts_data, int enable)
{
    if (enable) {
        FTS_INFO("fod down");
        ts_data->finger_in_fod = true;
        input_report_key(ts_data->input_dev, BTN_INFO, 1);
        update_fod_press_status(1);
        input_sync(ts_data->input_dev);
    } else {
        FTS_INFO("fod up");
        ts_data->finger_in_fod = false;
        input_report_key(ts_data->input_dev, BTN_INFO, 0);
        input_report_abs(ts_data->input_dev, ABS_MT_WIDTH_MAJOR, 0);
        input_report_abs(ts_data->input_dev, ABS_MT_WIDTH_MINOR, 0);
        update_fod_press_status(0);
        input_sync(ts_data->input_dev);
    }
}

static int fts_switch_report_rate(struct fts_ts_data *ts_data, bool on)
{
    int ret = 0;
    s32 value_1 = 135;
    s32 value_2 = 240;
    FTS_INFO("on: %d, set Report_Rate_status:%s", on, (on == true) ? "240HZ" : "135HZ");
    if (on == 0) {
        ts_data->report_rate_status = 135;
        /* update Report_Rate to 120HZ */
        ret = fts_thp_ic_write_interfaces(SET_REPORT_RATE_TYPE, &value_1, 2);
        if (ret < 0) {
            FTS_ERROR("failed send report rate cmd to switch Report_Rate to 135HZ, ret=%d", ret);
            return ret;
        }
    }
    if (on == 1) {
        ts_data->report_rate_status = 240;
        /* update Report_Rate to 240HZ */
        ret = fts_thp_ic_write_interfaces(SET_REPORT_RATE_TYPE, &value_2, 2);
        if (ret < 0) {
            FTS_ERROR("failed send report rate cmd to switch Report_Rate to 240HZ, ret=%d", ret);
            return ret;
        }
    }

    return ret;
}

int fts_set_idle_high_refresh_mode(u8 mode, int value)
{
    u8 buf_temp[3] = {0};
    bool modeSupport = true;
    switch (mode) {
    case SET_IDLE_HIGH_BASE_EN_TYPE:
        buf_temp[0] = mode;
        buf_temp[1] = 0x00;
        if (value)
            buf_temp[2] = 0x01;
        else
            buf_temp[2] = 0x00;
        break;
    case SET_IDLE_HIGH_BASE_T_TYPE:
        buf_temp[0] = mode;
        buf_temp[1] = ((value >> 8) & 0xFF);
        buf_temp[2] = (value & 0xFF);
        break;
    case SET_IDLE_HIGH_BASE_KEEP_TIME_TYPE:
        buf_temp[0] = mode;
        buf_temp[1] = ((value >> 8) & 0xFF);
        buf_temp[2] = (value & 0xFF);
        break;
    default:
        modeSupport = false;
        FTS_INFO("not support mode!");
        break;
    }

    FTS_DEBUG("idle mode: 0x%x, value: %d ", mode, value);

    return modeSupport == false ? -1 : fts_write(buf_temp, 3);
}

#define SCAN_MODE_ACTIVE_NORMAL             0       // 使得IC进入到 active 状态
#define SCAN_MODE_IDLE                      1       // 使得IC进入到 idle 状态
#define SCAN_MODE_ACTIVE_ALWAY_SEND         2       // 使得IC进入到 active 状态且一直传数据（仅在diff方案上适用）
int fts_htc_enter_idle(int *value)
{
    int ret;
    int idle_status = value[0];
    int idle_scan_cycle = value[1];
    int idle_scan_time = value[2];
    int high_refresh_en = 0;

    FTS_DEBUG("idle data0: %d, data1: %d, data2: %d", idle_status, value[1], value[2]);

    if (idle_status == SCAN_MODE_IDLE) {
        //high reflesh mode
        if (idle_scan_cycle != 0 && idle_scan_time != 0) {
            high_refresh_en = 1;
        }
    }
    ret = fts_set_idle_high_refresh_mode(SET_IDLE_HIGH_BASE_EN_TYPE, high_refresh_en);
    if (ret < 0)
        FTS_ERROR("fail send send SET_IDLE_HIGH_BASE_EN_TYPE cmd, ret= %d !", ret);
    if (high_refresh_en == 1) {
        /* set idle high refresh scan sycle */
        ret = fts_set_idle_high_refresh_mode(SET_IDLE_HIGH_BASE_T_TYPE, idle_scan_cycle);
        if (ret < 0)
            FTS_ERROR("fail send send SET_IDLE_HIGH_BASE_T_TYPE cmd, ret= %d !", ret);
        /* set idle high refresh keep time*/
        ret = fts_set_idle_high_refresh_mode(SET_IDLE_HIGH_BASE_KEEP_TIME_TYPE, idle_scan_time);
        if (ret < 0)
            FTS_ERROR("fail send send SET_IDLE_HIGH_BASE_KEEP_TIME_TYPE cmd, ret= %d !", ret);
    }
    ret = fts_thp_ic_write_interfaces(SET_IC_WORK_MODE_TYPE, (s32 *)&idle_status, 1);
    if (ret < 0)
        FTS_ERROR("fail send send idle cmd, ret= %d", ret);
    return ret;
}
#undef SCAN_MODE_ACTIVE_NORMAL
#undef SCAN_MODE_IDLE
#undef SCAN_MODE_ACTIVE_ALWAY_SEND

/*
 * 00: no reduce(100%)
 * 01: reduce 10%
 * ...
 * 09: reduce 90%
 */
static int fts_set_idle_threshold(int thresh)
{
    u8 writebuf[3] = { 0 };
    writebuf[0] = SET_IDLE_PERCENTAGE_THD_TYPE;
    writebuf[1] = 0x00;
    writebuf[2] = (u8)(thresh & 0xFF);
    return fts_write(writebuf, 3);
}

static int fts_htc_update_idle_baseline(void)
{
    u8 writebuf[3] = { 0 };
    writebuf[0] = SET_IDLE_BASE_TYPE;
    writebuf[1] = 0x00;
    writebuf[2] = 0x01;
    return fts_write(writebuf, 3);
}

/*
set ic freq hopping value
0-7 bit:freq;
7 bit 0x80:freq hopping enable
*/

int fts_htc_set_freq_hopping(int value)
{
    int ret = 0;
    u8 writebuf[3] = { 0 };
    writebuf[0] = SET_SCAN_FREQ_NUM_TYPE;
    writebuf[1] = 0x00;
    writebuf[2] = (u8)(value & 0x7F);
    ret = fts_write(writebuf, 3);
    if (ret < 0) {
        FTS_ERROR("data write(addr:%x) fail,value:%x,ret:%d",
                  writebuf[0], writebuf[2], ret);
    }
    //7bit
    writebuf[0] = SET_SCAN_FREQ_HOPPING_EN_TYPE;
    writebuf[1] = 0x00;
    writebuf[2] = (u8)(value & 0x80);
    ret = fts_write(writebuf, 3);
    if (ret < 0) {
        FTS_ERROR("data write(addr:%x) fail,value:%x,ret:%d",
                  writebuf[0], writebuf[2], ret);
    }
    return ret;
}

int fts_htc_set_normalize_study(int value)
{
    int ret = 0;
    u8 writebuf[3] = { 0 };

    if (value) {
        writebuf[0] = SET_BASE_REFRESH_EN_TYPE;
        writebuf[1] = 0x00;
        writebuf[2] = (u8) (value & 0xFF);
        ret = fts_write(writebuf, 3);
        if (ret < 0) {
            FTS_ERROR("data write(addr:%x) fail,value:%x,ret:%d", writebuf[0], writebuf[2], ret);
        }
    }
    return ret;
}

/*
set ic calibration value
0-3 bit mc calibra:0 close,1 enable;
4-7 bit sc calibra:0 close,1 enable
*/
int fts_htc_set_calibration(int value)
{
    int ret = 0;
    u8 writebuf[3] = { 0 };

    if (value == 0x11 || value == 0x12) {
        writebuf[0] = SET_BASE_REFRESH_EN_TYPE;
        writebuf[1] = 0x00;
        writebuf[2] = (u8)(value & 0x0F);
        ret = fts_write(writebuf, 3);
        if (ret < 0) {
            FTS_ERROR("data write(addr:%x) fail,value:%x,ret:%d",
                      writebuf[0], writebuf[2], ret);
        }
        return ret;
    }

    //0-3bit:
    writebuf[0] = SET_MC_CALIBRATION_EN_TYPE;
    writebuf[1] = 0x00;
    writebuf[2] = (u8)(value & 0x0F);
    ret = fts_write(writebuf, 3);
    if (ret < 0) {
        FTS_ERROR("data write(addr:%x) fail,value:%x,ret:%d",
                  writebuf[0], writebuf[2], ret);
    }
    //4-7bit
    writebuf[0] = SET_SC_CALIBRATION_EN_TYPE;
    writebuf[1] = 0x00;
    writebuf[2] = (u8)(value & 0xF0);
    ret = fts_write(writebuf, 3);
    if (ret < 0) {
        FTS_ERROR("data write(addr:%x) fail,value:%x,ret:%d",
                  writebuf[0], writebuf[2], ret);
    }
    return ret;
}

/*
set ic double_scan
value 1:success
*/
int fts_htc_set_double_scan(int value)
{
    int ret = 0;
    u8 writebuf[2] = { 0 };

    writebuf[0] = SET_IC_DOUBLE_SCAN;
    writebuf[1] = (u8)(value & 0xFF);
    ret = fts_write(writebuf, 2);
    if (ret < 0) {
        FTS_ERROR("data write(addr:%x) fail,value:%x,ret:%d",
                  writebuf[0], writebuf[1], ret);
    }
    return ret;
}

/*
set ic gesture_baseline_feedback,
value 1:success
*/
int fts_htc_set_gesture_feedback(int value)
{
    int ret = 0;
    u8 writebuf[2] = { 0 };

    writebuf[0] = SET_IC_GESTRUE_FEEDBACK;
    writebuf[1] = (u8)(value & 0xFF);
    ret = fts_write(writebuf, 2);
    if (ret < 0) {
        FTS_ERROR("data write(addr:%x) fail,value:%x,ret:%d",
                  writebuf[0], writebuf[1], ret);
    }
    return ret;
}


static int fts_htc_enable_empty_int(bool en)
{
    int ret = -1;

    ret = fts_write_reg(SET_EMPTY_INT_EN_TYPE, (en == true) ? 0x1 : 0x0);
    FTS_INFO("%s send empty int cmd %d, ret %d",
             ret ? "failed" : "success", en, ret);

    return ret;
}

// static int fts_set_down_up_thd(int *value)
// {
//  u8 writebuf[5] = { 0 };
//  writebuf[0] = SET_DOWN_UP_THD_TYPE;
//  writebuf[1] = (value[0] >> 8) & 0xff;
//  writebuf[2] = (value[0] & 0xff);
//  writebuf[3] = (value[1] >> 8) & 0xff;
//  writebuf[4] = (value[1] & 0xff);
//  return fts_write(writebuf, 5);
// }

static int fts_htc_enter_glove(int *value)
{
    int ret;
    int en = value[0];
    FTS_INFO("glove enable: %d, down_thd: %d, up_thd: %d", value[0], value[1], value[2]);
    ret = fts_write_reg(SET_GLOVE_EN_TYPE, en);
    if (ret < 0)
        FTS_ERROR("notify ic switch glove mode: %d failed!", en);
    //取消给FW写0x95命令，避免踩到0x96/0x97/0x98等寄存器，对温度获取/手势base状态获取有影响
    // ret = fts_set_down_up_thd(&value[1]);
    // if (ret < 0)
    //  FTS_ERROR("set down up level failed!");
    return ret;
}

#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
static void fts_gesture_debug_work_func(struct work_struct *work)
{
    struct fts_ts_data *ts_data = container_of(work,
        struct fts_ts_data, gesture_debug_work.work);
    u8 *debug_buf;
    int ret = 0;

    if (!ts_data->suspended || !(ts_data->debug_mode & DEBUG_MODE2)) {
        ts_data->gesture_debug_thread_running = false;
        return;
    }

    debug_buf = kzalloc(FTS_GES_DEBUG_MODE2_LEN, GFP_KERNEL);
    if (debug_buf) {
        ret = get_screen_off_gestrue_failure_debug_info(ts_data, debug_buf,
            FTS_GES_DEBUG_MODE2_LEN);
        FTS_INFO("gesture_debug: trigger=timer, user_mode=%d, e7_mode=0x%02x(%s), read_reg=%s, read_len=%d, ret=%d",
                 fts_gesture_debug_cmd_mode(ts_data->debug_mode), ts_data->debug_mode,
                 fts_gesture_debug_mode_name(ts_data->debug_mode),
                 fts_gesture_debug_reg_name(ts_data->debug_mode), FTS_GES_DEBUG_MODE2_LEN, ret);
        fts_show_touch_buffer_info(debug_buf, FTS_GES_DEBUG_MODE2_LEN);
        kfree(debug_buf);
    }

    /* reschedule if still in MODE2 and suspended */
    if (ts_data->suspended && (ts_data->debug_mode & DEBUG_MODE2)) {
        schedule_delayed_work(&ts_data->gesture_debug_work,
            msecs_to_jiffies(ts_data->gesture_debug_interval_ms));
    } else {
        ts_data->gesture_debug_thread_running = false;
    }
}
#endif

static void fts_set_cur_value(int mode_input, int *value_input)
{
    int mode = mode_input;
    s32 value = value_input[0];
    int touch_boost = -1;

    if (!fts_data || mode < 0) {
        FTS_ERROR("Error, fts_data is NULL or the parameter is incorrect");
        return;
    }
    FTS_INFO("touch mode:%d, value:%d", mode, value);

#ifdef CONFIG_FACTORY_BUILD
    if (fts_data->test_state) {
        FTS_WARNING("In selftest , ignore this cmd");
        return;
    }
#endif

    switch (mode) {
    case Touch_Boost_EN:
        FTS_INFO("notify hal to boost");
        add_common_data_to_buf(0, SET_CUR_VALUE, Touch_GAMETURBOTOOL_FOLLOWUP, 1, &touch_boost);
        break;
    case Touch_Empty_Int:
        fts_htc_enable_empty_int(!!value);
        break;
    case THP_LOCK_SCAN_MODE:
        fts_htc_enter_idle(value_input);
        break;
    case THP_FOD_DOWNUP_CTL:
        if (fts_data->enable_touch_raw)
            fts_set_fod_downup(fts_data, value);
        break;
    case THP_HAL_INIT_READY:
        FTS_INFO("hal init ready.");
        schedule_delayed_work(&fts_data->thp_signal_work, 1 * HZ);
        break;
    case THP_HAL_REPORT_RATE:
        /*
         * Default (Non-game state and non-tui state): 120Hz
         *   Manual switching command: adb shell "echo 0130078 > /sys/devices/platform/soc/11016000.spi6/spi_master/spi6/spi6.0/fts_htc_cmd"
         * Game: 240Hz
         *   Manual switching command: adb shell "echo 01300F0 > /sys/devices/platform/soc/11016000.spi6/spi_master/spi6/spi6.0/fts_htc_cmd"
         */
        fts_data->report_rate_status = value;
        if (fts_thp_ic_write_interfaces(SET_REPORT_RATE_TYPE, &value, 2) < 0)
            FTS_ERROR("Failed to switch Report_Rate to %d Hz", value);
        break;
    case THP_IDLE_BASALINE_UPDATE:
        fts_htc_update_idle_baseline();
        break;
#if defined(TOUCH_THP_SUPPORT) && defined(TOUCH_DUMP_TIC_SUPPORT)
    case Touch_THP_Dump:
        if (value == DUMP_OFF || value == DUMP_ON) {
            FTS_DEBUG("change dump state(%d) as %d", fts_data->dump_type, value);
            fts_data->dump_type = value;
        }
        break;
    case Touch_Test_Test_Mode:
        if (value > 0) {
            fts_data->dump_type = DUMP_ON;
        } else {
            fts_data->dump_type = DUMP_OFF;
        }
        break;
    case Touch_Force_Tic_Dump:
        fts_data->force_tic_dump = !!value;
        FTS_INFO("force_tic_dump set to %d", fts_data->force_tic_dump);
        break;
#endif /* TOUCH_THP_SUPPORT */ /* TOUCH_DUMP_TIC_SUPPORT */
    case THP_IDLE_THD:
        if (fts_data->enable_touch_raw)
            fts_set_idle_threshold(value);
        break;
    case THP_BASE_STATUS: //no nothing, eliminate warning log
        break;
    case THP_GLOVE_STATUS:
        fts_htc_enter_glove(value_input);
        break;
    case THP_IC_FREQ_HOPPING:
        fts_htc_set_freq_hopping(value);
        break;
    case THP_NORMALIZE_STUDY_SCAN:
        fts_htc_set_normalize_study(value);
        break;
    case THP_IC_CALIBRATION:
        fts_htc_set_calibration(value);
        break;
    case THP_IC_DOUBLE_SCAN:
        fts_htc_set_double_scan(value);
        break;
    case THP_IC_GESTRUE_FEEDBACK:
        fts_htc_set_gesture_feedback(value);
        break;
    case THP_HAL_IDLE_RATE:
        /*
         * Default (Non-game state and non-tui state): idle-240Hz 5s + idle-120Hz others
         *   Manual switching command: adb shell "echo 01100F0 > /sys/devices/platform/soc/ac0000.qcom,qupv3_1_geni_se/a88000.spi/spi_master/spi0/spi0.0/fts_htc_cmd"
         * Game: idle-120Hz
         *   Manual switching command: adb shell "echo 0110078 > /sys/devices/platform/soc/ac0000.qcom,qupv3_1_geni_se/a88000.spi/spi_master/spi0/spi0.0/fts_htc_cmd"
         */
        if (fts_thp_ic_write_interfaces(SET_IDLE_RATE_TYPE, &value, 2) < 0)
            FTS_ERROR("Failed to switch Idle_Rate from %dHz to %dHz", fts_data->idle_rate_status, value);
        else
            fts_data->idle_rate_status = value;
        break;
    case TOUCH_FINGERPRINT_AUTHSTATE:
        fts_data->fingerprint_authstate = value;
        break;
#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    case Touch_Gesture_Debug_Mode: {
        u8 new_mode;
        FTS_INFO("set gesture debug mode: XX=%d", value);
        /*
         * HAL command: service call ITouchFeature 9 i32 0 i32 45 i32 XX
         *   XX=0: E7=0x00, successful gesture triggers IRQ, read E1 220B
         *   XX=1: E7=0x01, abnormal/successful gesture triggers IRQ, read E1 220B
         *   XX=2: E7=0x02, any touch triggers IRQ, read E1 220B
         *   XX=3: E7=0x04, driver polls E8 50B every 50ms
         *   XX=4: E7=0x08, volkey trigger reads E8 2056B
         */
        switch (value) {
        case 0: new_mode = 0; break;
        case 1: new_mode = DEBUG_MODE0; break;  /* 0x01 */
        case 2: new_mode = DEBUG_MODE1; break;  /* 0x02 */
        case 3: new_mode = DEBUG_MODE2; break;  /* 0x04 */
        case 4: new_mode = DEBUG_MODE3; break;  /* 0x08 */
        default: new_mode = (u8)value; break;
        }
        FTS_INFO("gesture_debug: trigger=command, user_mode=%d, e7_mode=0x%02x(%s), write_reg=E7, write_val=0x%02x",
                 value, new_mode, fts_gesture_debug_mode_name(new_mode), new_mode);

        /* stop MODE2 timer if it was running */
        if (fts_data->gesture_debug_thread_running) {
            cancel_delayed_work_sync(&fts_data->gesture_debug_work);
            fts_data->gesture_debug_thread_running = false;
        }

        /* always write E7 register with the mapped value */
        set_screen_off_gestrue_failure_debug_mode(fts_data, new_mode);

        /* set fod_size=220 to read E1 on every gesture IRQ */
        fts_data->touch_fod_size = FTS_GES_DEBUG_MODE01_LEN;
        FTS_INFO("touch_fod_size=%d", fts_data->touch_fod_size);

        /* XX=3: start MODE2 timer to poll E8 every 50ms */
        if ((new_mode & DEBUG_MODE2) && fts_data->suspended) {
            fts_data->gesture_debug_thread_running = true;
            schedule_delayed_work(&fts_data->gesture_debug_work,
                msecs_to_jiffies(fts_data->gesture_debug_interval_ms));
        }
        break;
    }
#endif
    default:
        FTS_WARNING("not support mode!");
        break;
    }
}

static void fts_reset_mode(common_data_t *common_data)
{
    int mode = common_data->mode;
    if (mode == Touch_Game_Mode) {
        fts_restore_normal_mode();
        fts_data->gamemode_enabled = false;
        fts_data->is_expert_mode = false;
        /* Disable instantaneous sampling */
        fts_write_reg(0x8E, false);
    } else if (mode < Touch_Report_Rate)
        fts_restore_mode_value(mode, GET_DEF_VALUE);
    else
        FTS_ERROR("mode:%d don't support", mode);
    FTS_INFO("mode:%d reset", mode);
    fts_update_touchmode_data(fts_data);
}

static void fts_get_mode_value(common_data_t *common_data)
{
    int mode = common_data->mode;
    int *value = (int *)common_data->data_buf;
    int value_type = value[0];

    if (mode < Touch_Mode_NUM && mode >= 0) {
        value[0] = touch_mode[mode][value_type];
        FTS_INFO("mode:%d, value_type:%d, value:%d", mode, value_type, touch_mode[mode][value_type]);
    } else {
        FTS_ERROR("mode:% d don't support", mode);
    }
}

static void fts_get_mode_all(common_data_t *common_data)
{
    int mode = common_data->mode;
    int *value = (int *)common_data->data_buf;
    if (mode < Touch_Mode_NUM && mode >= 0) {
        value[0] = touch_mode[mode][GET_CUR_VALUE];
        value[1] = touch_mode[mode][GET_DEF_VALUE];
        value[2] = touch_mode[mode][GET_MIN_VALUE];
        value[3] = touch_mode[mode][GET_MAX_VALUE];
    } else {
        FTS_ERROR("mode:%d don't support", mode);
    }
    FTS_INFO("mode:%d, value:%d:%d:%d:%d", mode,
             value[0], value[1], value[2], value[3]);

}

int fts_enable_touch_raw(int en)
{
    int ret = 0, retry = 3;
    u8 read_value;
    u8 write_value = en ? TYPE_THP : TYPE_TIC;

    FTS_DEBUG("type: %s", en ? "Enable" : "Disable");

    while (retry--) {
        ret = fts_write_reg(SET_THP_MODE_EN_TYPE, write_value);
        if (ret < 0) {
            FTS_ERROR("enable touch raw failed, en:%d\n", en);
            msleep(1);
            continue;
        }

        ret = fts_read_reg(SET_THP_MODE_EN_TYPE, &read_value);
        if (ret < 0) {
            FTS_ERROR("read failed, remain retry:%d\n", retry);
            msleep(1);
        } else if (write_value != read_value) {
            FTS_ERROR("write:0x%x, read:0x%x, remain retry:%d",
                      write_value, read_value, retry);
            ret = -EINVAL;
            msleep(1);
        } else {
            break;
        }
    }

    if (ret >= 0)
        fts_data->enable_touch_raw = en ? true : false;

    return ret;
}

/* some type has not been achieve */
static int fts_touch_doze_analysis(int value)
{
    int result = 0;

    if (!fts_data || (fts_data->suspended && (value != ENTER_RESUME))) {
        FTS_INFO("%s touch in suspend, return\n", __func__);
        return result;
    }

    switch (value) {
    case POWER_RESET:
        break;
    case RELOAD_FW:
        queue_work(fts_data->ts_workqueue, &fts_data->fwupg_work);
        break;
    case ENABLE_IRQ:
        fts_irq_enable();
        break;
    case DISABLE_IRQ:
        fts_irq_disable();
        break;
    case REGISTER_IRQ:
        fts_irq_disable();
        free_irq(fts_data->irq, fts_data);
        if (!request_threaded_irq(fts_data->irq, NULL, fts_irq_handler,
                                  IRQF_TRIGGER_FALLING | IRQF_ONESHOT,
                                  "xiaomi_tp" FTS_DRIVER_NAME, fts_data)) {
            FTS_INFO("%s Request irq successfully\n", __func__);
            fts_irq_enable();
        }
        break;
    case IRQ_PIN_LEVEL:
        result = gpio_get_value(fts_data->pdata->irq_gpio) == 0 ? 0 : 1;
        break;
    case ENTER_SUSPEND:
        schedule_resume_suspend_work(TOUCH_ID, false);
        break;
    case ENTER_RESUME:
        schedule_resume_suspend_work(TOUCH_ID, true);
        break;
    case POWER_ON:
        result = fts_power_source_ctrl_simplify(fts_data, ENABLE);
        if (result) {
            FTS_ERROR("failed power on");
        }
        break;
    case POWER_OFF:
        result = fts_power_source_ctrl_simplify(fts_data, DISABLE);
        if (result) {
            FTS_ERROR("failed power off");
        }
        break;
    default:
        FTS_INFO("%s don't support touch doze analysis\n", __func__);
        break;
    }

    return result;
}

static void fts_charger_status_recovery(struct fts_ts_data *ts_data)
{
    FTS_DEBUG("%s, recover charger state:%d\n", __func__, ts_data->charger_status);
    fts_charger_on(ts_data, ts_data->charger_status);
}

static void fts_game_idle_high_refresh_recovery(struct fts_ts_data *ts_data)
{
    if (ts_data->gamemode_enabled) {
        FTS_DEBUG("%s, gamemode enabled, recover game_idle_high_refresh\n", __func__);
        fts_write_reg(0x8E, true);
    }
}
static void fts_report_rate_recovery(struct fts_ts_data *ts_data)
{
    s32 value = 135;
    if (ts_data->report_rate_status == 135) {
        FTS_DEBUG("%s, recover report_rate to %d\n", __func__, ts_data->report_rate_status);
        /* recover Report_Rate to 135HZ */
        if (fts_thp_ic_write_interfaces(SET_REPORT_RATE_TYPE, &value, 2) < 0) {
            FTS_ERROR("%s, Failed to switch Report_Rate to 135HZ", __func__);
        }
    }
}
static void fts_fod_status_recovery(struct fts_ts_data *ts_data)
{
    if (ts_data->gesture_status & GESTURE_LONGPRESS_EVENT) {
        FTS_INFO("enable CF register bit1(FOD)");
        fts_fod_reg_write(FTS_REG_GESTURE_FOD_ON, true);
    }
}

static void fts_game_mode_recovery(struct fts_ts_data *ts_data)
{
    /* use default value */
    touch_mode[Touch_Game_Mode][GET_CUR_VALUE] = touch_mode[Touch_Game_Mode][GET_DEF_VALUE];
    touch_mode[Touch_Panel_Orientation][GET_CUR_VALUE] = touch_mode[Touch_Panel_Orientation][GET_DEF_VALUE];
    touch_mode[Touch_Edge_Filter][GET_CUR_VALUE] = touch_mode[Touch_Edge_Filter][GET_DEF_VALUE];
    fts_update_touchmode_data(ts_data);
}

static void fts_palm_mode_recovery(struct fts_ts_data *ts_data)
{
    int ret = 0;
    if (ts_data->enable_touch_raw)
        return;
    ret = fts_palm_on(ts_data, !!ts_data->palm_sensor_switch);
    if (ret < 0)
        FTS_ERROR("set palm sensor cmd failed: %d\n", ts_data->palm_sensor_switch);
}

static void fts_init_touchmode_data(struct fts_ts_data *ts_data)
{
    struct fts_ts_platform_data *pdata = ts_data->pdata;
    /* Touch Game Mode Switch */
    touch_mode[Touch_Game_Mode][GET_MAX_VALUE] = 1;
    touch_mode[Touch_Game_Mode][GET_MIN_VALUE] = 0;
    touch_mode[Touch_Game_Mode][GET_DEF_VALUE] = 0;
    touch_mode[Touch_Game_Mode][SET_CUR_VALUE] = 0;
    touch_mode[Touch_Game_Mode][GET_CUR_VALUE] = 0;
    /* Acitve Mode */
    touch_mode[Touch_Active_MODE][GET_MAX_VALUE] = 1;
    touch_mode[Touch_Active_MODE][GET_MIN_VALUE] = 0;
    touch_mode[Touch_Active_MODE][GET_DEF_VALUE] = 0;
    touch_mode[Touch_Active_MODE][SET_CUR_VALUE] = 0;
    touch_mode[Touch_Active_MODE][GET_CUR_VALUE] = 0;
    /* UP_THRESHOLD */
    touch_mode[Touch_UP_THRESHOLD][GET_MAX_VALUE] = 5;
    touch_mode[Touch_UP_THRESHOLD][GET_MIN_VALUE] = 1;
    touch_mode[Touch_UP_THRESHOLD][GET_DEF_VALUE] = pdata->touch_def_array[0];
    touch_mode[Touch_UP_THRESHOLD][SET_CUR_VALUE] = pdata->touch_def_array[0];
    touch_mode[Touch_UP_THRESHOLD][GET_CUR_VALUE] = pdata->touch_def_array[0];
    /* Tolerance */
    touch_mode[Touch_Tolerance][GET_MAX_VALUE] = 5;
    touch_mode[Touch_Tolerance][GET_MIN_VALUE] = 1;
    touch_mode[Touch_Tolerance][GET_DEF_VALUE] = pdata->touch_def_array[1];
    touch_mode[Touch_Tolerance][SET_CUR_VALUE] = pdata->touch_def_array[1];
    touch_mode[Touch_Tolerance][GET_CUR_VALUE] = pdata->touch_def_array[1];
    /* Aim_Sensitivity */
    touch_mode[Touch_Aim_Sensitivity][GET_MAX_VALUE] = 5;
    touch_mode[Touch_Aim_Sensitivity][GET_MIN_VALUE] = 1;
    touch_mode[Touch_Aim_Sensitivity][GET_DEF_VALUE] = pdata->touch_def_array[2];
    touch_mode[Touch_Aim_Sensitivity][SET_CUR_VALUE] = pdata->touch_def_array[2];
    touch_mode[Touch_Aim_Sensitivity][GET_CUR_VALUE] = pdata->touch_def_array[2];
    /* Tap_Stability */
    touch_mode[Touch_Tap_Stability][GET_MAX_VALUE] = 5;
    touch_mode[Touch_Tap_Stability][GET_MIN_VALUE] = 1;
    touch_mode[Touch_Tap_Stability][GET_DEF_VALUE] = pdata->touch_def_array[3];
    touch_mode[Touch_Tap_Stability][SET_CUR_VALUE] = pdata->touch_def_array[3];
    touch_mode[Touch_Tap_Stability][GET_CUR_VALUE] = pdata->touch_def_array[3];
    /* panel orientation */
    touch_mode[Touch_Panel_Orientation][GET_MAX_VALUE] = 3;
    touch_mode[Touch_Panel_Orientation][GET_MIN_VALUE] = 0;
    touch_mode[Touch_Panel_Orientation][GET_DEF_VALUE] = 0;
    touch_mode[Touch_Panel_Orientation][SET_CUR_VALUE] = 0;
    touch_mode[Touch_Panel_Orientation][GET_CUR_VALUE] = 0;
    /* Expert_Mode */
    touch_mode[Touch_Expert_Mode][GET_MAX_VALUE] = 3;
    touch_mode[Touch_Expert_Mode][GET_MIN_VALUE] = 1;
    touch_mode[Touch_Expert_Mode][GET_DEF_VALUE] = 1;
    touch_mode[Touch_Expert_Mode][SET_CUR_VALUE] = 1;
    touch_mode[Touch_Expert_Mode][GET_CUR_VALUE] = 1;
    /* edge filter area */
    touch_mode[Touch_Edge_Filter][GET_MAX_VALUE] = 3;
    touch_mode[Touch_Edge_Filter][GET_MIN_VALUE] = 0;
    touch_mode[Touch_Edge_Filter][GET_DEF_VALUE] = 2;
    touch_mode[Touch_Edge_Filter][SET_CUR_VALUE] = 2;
    touch_mode[Touch_Edge_Filter][GET_CUR_VALUE] = 2;
    FTS_INFO("touchfeature value init done");
}

static int fts_read_palm_data(void)
{
    int ret = 0;
    u8 reg_value;
    if (fts_data == NULL)
        return -EINVAL;
    ret = fts_read_reg(FTS_PALM_DATA, &reg_value);
    if (ret < 0) {
        FTS_ERROR("read palm data error\n");
        return -EINVAL;
    }
    if (reg_value == 0x01)
        update_palm_sensor_value(1);
    else if (reg_value == 0x00)
        update_palm_sensor_value(0);
    if (reg_value == 0x00 || reg_value == 0x01)
        FTS_INFO("update palm data:0x%02X", reg_value);
    return 0;
}

static int fts_palm_sensor_write(int value)
{
    int ret = 0;
    if (fts_data == NULL)
        return -EINVAL;
    fts_data->palm_sensor_switch = value;
    if (fts_data->suspended || fts_data->enable_touch_raw)
        return 0;
    ret = fts_palm_on(fts_data, !!value);
    if (ret < 0)
        FTS_ERROR("set palm sensor cmd failed: %d\n", value);
    if (!fts_data->palm_sensor_switch) {
        FTS_INFO("disable palm reg and update palm_status_value for palm_sensor node :%d", 0);
        update_palm_sensor_value(0);
    }
    return ret;
}

static u8 fts_panel_vendor_read(void)
{
    if (fts_data)
        return fts_data->lockdown_info[0];
    else
        return 0;
}
static u8 fts_panel_color_read(void)
{
    if (fts_data)
        return fts_data->lockdown_info[2];
    else
        return 0;
}

static u8 fts_panel_display_read(void)
{
    if (fts_data)
        return fts_data->lockdown_info[1];
    else
        return 0;
}
static char fts_touch_vendor_read(void)
{
    return '3';
}

#if defined(TOUCH_THERMAL_TEMPERATURE) && !defined(CONFIG_FACTORY_BUILD)
static int fts_set_thermal_temp(int temp)
{
    int ret = 0;

    FTS_DEBUG("temp: %d", temp);
    ret = fts_write_reg(SET_TEMPERATURE_STATUS_EN_TYPE, temp);
    if (ret < 0)
        FTS_ERROR("failed send temp:%d", temp);

    return ret;
}
#endif

static void tpdbg_shutdown(struct fts_ts_data *ts_data, bool enable)
{
    if (enable)
        fts_data->poweroff_on_sleep = true;

    schedule_resume_suspend_work(TOUCH_ID, !enable);
}

static void tpdbg_suspend(struct fts_ts_data *ts_data, bool enable)
{
    schedule_resume_suspend_work(TOUCH_ID, !enable);
}

static int tpdbg_open(struct inode *inode, struct file *file)
{
    file->private_data = inode->i_private;
    return 0;
}

static ssize_t tpdbg_read(struct file *file, char __user *buf, size_t size, loff_t *ppos)
{
    const char *str = "cmd support as below:\n"
                      "\n echo \"irq-disable\" or \"irq-enable\" to ctrl irq\n"
                      "\n echo \"tp-suspend-en\" or \"tp-suspend-off\" to ctrl panel in or off suspend status\n"
                      "\n echo \"tp-sd-en\" or \"tp-sd-off\" to ctrl panel in or off sleep status\n";
    loff_t pos = *ppos;
    int len = strlen(str);
    if (pos < 0)
        return -EINVAL;
    if (pos >= len)
        return 0;
    if (copy_to_user(buf, str, len))
        return -EFAULT;
    *ppos = pos + len;
    return len;
}

static ssize_t tpdbg_write(struct file *file, const char __user *buf, size_t size, loff_t *ppos)
{
    struct fts_ts_data *ts_data = file->private_data;
    char *cmd = kzalloc(size, GFP_KERNEL);
    int ret = size;
    if (!cmd)
        return -ENOMEM;
    if (copy_from_user(cmd, buf, size)) {
        ret = -EFAULT;
        goto out;
    }
    if (!strncmp(cmd, "irq-disable", 11))
        fts_irq_disable();
    else if (!strncmp(cmd, "irq-enable", 10))
        fts_irq_enable();
    else if (!strncmp(cmd, "tp-suspend-en", 13))
        tpdbg_suspend(ts_data, true);
    else if (!strncmp(cmd, "tp-suspend-off", 14))
        tpdbg_suspend(ts_data, false);
    else if (!strncmp(cmd, "tp-sd-en", 8))
        tpdbg_shutdown(ts_data, true);
    else if (!strncmp(cmd, "tp-sd-off", 9))
        tpdbg_shutdown(ts_data, false);
out:
    kfree(cmd);
    return ret;
}

static int tpdbg_release(struct inode *inode, struct file *file)
{
    file->private_data = NULL;
    return 0;
}

#ifdef TPDEBUG_IN_D
static const struct file_operations tpdbg_operations = {
    .owner = THIS_MODULE,
    .open = tpdbg_open,
    .read = tpdbg_read,
    .write = tpdbg_write,
    .release = tpdbg_release,
};
#else
static const struct proc_ops tpdbg_operations = {
    /* .owner = THIS_MODULE, */
    .proc_open = tpdbg_open,
    .proc_read = tpdbg_read,
    .proc_write = tpdbg_write,
    .proc_release = tpdbg_release,
};

int fts_proc_init(void)
{
    struct proc_dir_entry *entry;
    touch_debug = proc_mkdir_data("tp_debug", 0777, NULL, NULL);
    if (IS_ERR_OR_NULL(touch_debug))
        return -ENOMEM;
    entry = proc_create("switch_state", 0644, touch_debug, &tpdbg_operations);
    if (IS_ERR_OR_NULL(entry)) {
        FTS_ERROR("create node fail");
        remove_proc_entry("tp_debug", NULL);
        return -ENOMEM;
    }
    return 0;
}

void fts_proc_remove(void)
{
    remove_proc_entry("switch_state", touch_debug);
    remove_proc_entry("tp_debug", NULL);
}
#endif

/* add hardware_param/hardware_operation interface */
int fts_get_x_resolution(void)
{
    return FTS_X_MAX_DISPLAY_DEFAULT;
}

int fts_get_y_resolution(void)
{
    return FTS_Y_MAX_DISPLAY_DEFAULT;
}

int fts_get_rx_num(void)
{
    return FOCALTECH_RX_NUM;
}

int fts_get_tx_num(void)
{
    return FOCALTECH_TX_NUM;
}

int fts_get_super_resolution_factor(struct fts_ts_data *ts_data)
{
    if (!ts_data)
        return -1;
    return ts_data->pdata->super_resolution_factors;
}

static int fts_fw_version_read(char *buf)
{
    int ret = 0, cnt = 0;
    u8 fwver = 0;

    if (!fts_data)
        return -1;

    mutex_lock(&fts_data->input_dev->mutex);
#if FTS_ESDCHECK_EN
    fts_esdcheck_proc_busy(fts_data, 1);
#endif
    ret = fts_read_reg(FTS_REG_FW_VER, &fwver);
#if FTS_ESDCHECK_EN
    fts_esdcheck_proc_busy(fts_data, 0);
#endif
    if ((ret < 0) || (fwver == 0xFF) || (fwver == 0x00))
        cnt += snprintf(&buf[cnt], 64, "get tp fw version fail!\n");
    else
        cnt += snprintf(&buf[cnt], 64, "%02x\n", fwver);
    mutex_unlock(&fts_data->input_dev->mutex);

    return 0;
}

int fts_resume_suspend(bool resume, u8 gesture_type)
{
    if (resume) {
        fts_ts_resume(fts_data->dev);
    } else {
        fts_ts_suspend(fts_data->dev);
    }
    return 0;
}

/* to do */
int fts_get_system_info(char *buf)
{
    return 0;
}

int fts_get_ito_raw(char *data_dump_buf)
{
    return 0;
}

int fts_get_mutual_raw(char *data_dump_buf)
{
    return 0;
}

int fts_get_mutual_raw_lp(char *data_dump_buf)
{
    return 0;
}

int fts_get_ss_raw(char *data_dump_buf)
{
    return 0;
}

int fts_get_ss_raw_lp(char *data_dump_buf)
{
    return 0;
}

int fts_get_mutual_cx_lp(char *data_dump_buf)
{
    return 0;
}

int fts_get_ss_ix(char *data_dump_buf)
{
    return 0;
}

static inline void fts_read_data_swap(char *data, int len)
{
    int i = 0;
    char c = 0;
    char *buf = (char *)data;
    /* Byte order transposition */
    while (i < len) {
        c = buf[i];
        buf[i] = buf[i + 1];
        buf[i + 1] = c;
        i = i + 2;
    }
}

void converhex(u8 hex[4], int data)
{
    int value = data;
    FTS_DEBUG("[converhex] data before hex is: %d\n", data);
    hex[0] = (value & 0xFF);
    hex[1] = ((value >> 8) & 0xFF);
    hex[2] = ((value >> 16) & 0xFF);
    hex[3] = ((value >> 24) & 0xFF);
    FTS_DEBUG("[converhex] hex after hex is: %s\n", hex);
}

/*
int integer_conver(u8* value)
{
    char* p;
    int input = 0;
    FTS_INFO("[integer_conver] value before integer is: %s\n",value);
    for (p = value; *p != '\0'; p++) {
    if (*p >= '0' && *p <= '9') {
        input = input * 10 + (*p - '0');
    } else {
        break;
    }
    }
    FTS_INFO("[integer_conver] input after integer is: %d\n",input);
    return input;
}*/

/*
void analy_open_data(u8* buf, unsigned int* input)
{
    const char* p = buf;
    bool new_data = false;
    int i = 0;
    int para_cnt = 0;
    memset(input, 0x00, sizeof(int) * 512);
    for (p = buf; *p != '\0'; p++) {
        if (*p >= '0' && *p <= '9') {
            input[i] = input[i] * 10 + (*p - '0');
            if (!new_data) {
                new_data = true;
                para_cnt++;
            }
        } else if (*p == ',' || *p == ' ') {
            if (new_data) {
                i++;
                new_data = false;
            }
        } else {
            break;
        }
    }
    for (i = 0; i < para_cnt; i++) {
        FTS_INFO("input[i:%d]:%d\n", i, input[i]);
    }
}*/

static u32 buf_len_temp[] = {2, 2, 2, 2, 2, 2, 1 , 1, 1, 1, 2, 2, 2, 2, 8, 1, 2, 2, 2};
static inline int fts_poll_data_convert(char *tpframe)
{
    u32 buf_size = 0;
    u32 temp_len = 0;
    u8 i = 0;
    u32 j = 0;
    char temp = 0;
    char *touch_buf = tpframe;
    buf_size = sizeof(buf_len_temp) / sizeof(u32);

    for (i = 0; i < buf_size; i++) {
        if ((buf_len_temp[i] == 2) || (buf_len_temp[i] > 4)) {
            temp_len = buf_len_temp[i];
            while (temp_len) {
                temp = touch_buf[j];
                touch_buf[j] = touch_buf[j + 1];
                touch_buf[j + 1] = temp;
                j = j + 2;
                temp_len = temp_len - 2;
            }
        } else if (buf_len_temp[i] == 4) {
            temp = touch_buf[j];
            touch_buf[j] = touch_buf[j + 3];
            touch_buf[j + 3] = temp;
            temp = touch_buf[j + 1];
            touch_buf[j + 1] = touch_buf[j + 2];
            touch_buf[j + 2] = temp;
            j = j + 4;
        } else if (buf_len_temp[i] == 1) {
            j = j + 1;
        } else {
            FTS_INFO("buffer len error,buf_len_temp[%d] = %d!!!", i, buf_len_temp[i]);
            return -EIO;
        }
    }

    return 0;
}

int fts_thp_ic_write_interfaces_reg(u8 addr, u8 value)
{
    int ret = 0;
    u8 val = 0;

    switch (addr) {
    case SET_GESTURE_EN_TYPE:
        ret = fts_write_reg(addr, value);
        break;
    case SET_DOUBLE_AND_SINGLE_CLICK_EN_TYPE:
        ret = fts_read_reg(addr, &val);
        if (ret < 0) {
            FTS_ERROR("read %d fail!", addr);
        }
        val |= (value & 0x90);
        ret = fts_write_reg(addr, val);
        break;
    case SET_IC_WORK_MODE_TYPE:
        if (value == 2)
            value = 0;
        ret = fts_write_reg(addr, value);
        break;
    case SET_FOD_EN_TYPE:
        ret = fts_write_reg(addr, value);
        break;
    case SET_GAME_MODE_EN_TYPE:
        ret = fts_write_reg(addr, value);
        break;
    case SET_CHARGING_STATUS_EN_TYPE:
        ret = fts_write_reg(addr, value);
        break;
    default:
        FTS_ERROR("not define cmd!");
        return -1;
        break;
    }

    if (ret < 0)
        FTS_ERROR("set mode: 0x%x failed!", addr);
    return ret;
}

int fts_thp_ic_write_interfaces(u8 addr, s32 *value, int value_len)
{
    u8 hex[4];
    u8 writebuf[512];
    int input = value[0];
    writebuf[0] = addr;
    if (htc_ic_mode == IC_MODE_44) {
        int i = 0;
        int index = 0;
        unsigned int *input_data = value;
        if (value_len > sizeof(writebuf)) {
            FTS_ERROR("value_len %d exceeds writebuf size", value_len);
            return -EINVAL;
        }
        /* analy_open_data(value,input_data); */
        /* input_data = value; */
        for (i = 0; i < value_len; i++) {
            FTS_INFO("open_data:input_data[index:%d]:%d\n", i, input_data[i]);
            converhex(hex, input_data[i]);
            writebuf[index] = hex[0];
            FTS_INFO("open_data:writebuf[index:%d]:%x\n", index, writebuf[index]);
            ++index;
        }
        return fts_write(writebuf, value_len);
    } else {
        /* input = integer_conver(value); */
        converhex(hex, input);
        if ((addr == SET_GESTURE_EN_TYPE) || (addr == SET_DOUBLE_AND_SINGLE_CLICK_EN_TYPE) || (addr == SET_CHARGING_STATUS_EN_TYPE) \
            || (addr == SET_IC_WORK_MODE_TYPE) || (addr == SET_FOD_EN_TYPE) || (addr == SET_GAME_MODE_EN_TYPE)) {
            return fts_thp_ic_write_interfaces_reg(addr, hex[0]);
        } else {
            if (input <= 255) {
                writebuf[1] = 0x00;
                writebuf[2] = hex[0];
                FTS_INFO("mode:%d, writebuf[0]:%x, writebuf[1]:%x, writebuf[2]:%x\n", htc_ic_mode, writebuf[0], writebuf[1], writebuf[2]);
            } else {
                writebuf[1] = hex[1];
                writebuf[2] = hex[0];
                FTS_INFO("mode:%d, writebuf[0]:%x, writebuf[1]:%x, writebuf[2]:%x\n", htc_ic_mode, writebuf[0], writebuf[1], writebuf[2]);
            }
            return fts_write(writebuf, 3);
        }
    }
    return -1;
}

int fts_thp_ic_read_interfaces(u8 addr, u8 *value, int value_len)
{
    int ret;
    ret = fts_read(&addr, sizeof(u8), value, value_len);
    if (ret < 0) {
        FTS_ERROR("thp ic read is failed!!\n");
        return -1;
    }

    if ((addr == SET_GESTURE_EN_TYPE) || (addr == SET_DOUBLE_AND_SINGLE_CLICK_EN_TYPE) || (addr == SET_CHARGING_STATUS_EN_TYPE) \
        || (addr == SET_IC_WORK_MODE_TYPE) || (addr == SET_FOD_EN_TYPE) || (addr == SET_GAME_MODE_EN_TYPE)) {
        if (addr == SET_IC_WORK_MODE_TYPE) {
            if (value[0] == 0)
                value[1] = WORK_ACTIVE_MODE;
            else if (value[0] == 1)
                value[1] = WORK_IDLE_MODE;
            else
                value[1] = WORK_SLEEP_MODE;
        } else {
            value[1] = value[0];
            value[0] = 0x00;
        }
    }

    FTS_INFO("BIG_SMALL_CHANGE before  mode:%d, addr:%x, readbuf[0]:%x, readbuf[1]:%x\n", htc_ic_mode, addr, value[0], value[1]);
#ifdef BIG_SMALL_CHANGE
    if (htc_ic_mode == IC_MODE_49)
        fts_poll_data_convert((char *)value);
    //fts_read_data_swap(value, value_len);
    else
        fts_read_data_swap(value, value_len);
#endif
    FTS_INFO("BIG_SMALL_CHANGE after  mode:%d, addr:%x, readbuf[0]:%x, readbuf[1]:%x\n", htc_ic_mode, addr, value[0], value[1]);
    return 0;
}

int fts_htc_ic_setModeValue(common_data_t *common_data)
{
    int i = 0;
    int mode = common_data->mode;
    /* u8 *value = (u8*) common_data->data_buf; */
    s32 *value = (s32 *) common_data->data_buf;
    int value_len = common_data->data_len;
    /* u8 addr;//addr supported by fw */
    int ret = 0;

    FTS_INFO("mode: %d", mode);
    // FTS_INFO("mode: %d, value: %p, value_len: %d", mode, value, value_len);
    for (i = 0; i < value_len; i++) {
        FTS_INFO("value[i:%d]:%x", i, value[i]);
    }
    if (mode < 3000) {
        FTS_ERROR("mode is error!!\n");
        return -1;
    }

    htc_ic_mode = mode;
    switch (mode) {
    case IC_MODE_0:
        ret = fts_thp_ic_write_interfaces(SET_IDLE_THD_TYPE, value, value_len);
        break;
    case IC_MODE_1:
        ret = fts_thp_ic_write_interfaces(SET_IDLE_RATE_TYPE, value, value_len);
        break;
    case IC_MODE_2:
        ret = fts_thp_ic_write_interfaces(SET_ENTER_SLEEP_MODE_TYPE, value, value_len);
        break;
    case IC_MODE_3:
        ret = fts_thp_ic_write_interfaces(SET_VSYNC_EN_TYPE, value, value_len);
        break;
    case IC_MODE_4:
        ret = fts_thp_ic_write_interfaces(SET_HSYNC_EN_TYPE, value, value_len);
        break;
    case IC_MODE_5:
        ret = fts_thp_ic_write_interfaces(SET_FOD_EN_TYPE, value, value_len);
        break;
    case IC_MODE_6:
        ret = fts_thp_ic_write_interfaces(SET_REPORT_RATE_TYPE, value, value_len);
        break;
    case IC_MODE_7:
        ret = fts_thp_ic_write_interfaces(SET_SCAN_FREQ_TYPE, value, value_len);
        break;
    case IC_MODE_8:
        ret = fts_thp_ic_write_interfaces(SET_SCAN_FREQ_HOPPING_EN_TYPE, value, value_len);
        break;
    case IC_MODE_9:
        ret = fts_thp_ic_write_interfaces(SET_AFE_EN_TYPE, value, value_len);
        break;
    case IC_MODE_10:
        ret = fts_thp_ic_write_interfaces(SET_MC_SCAN_EN_TYPE, value, value_len);
        break;
    case IC_MODE_11:
        ret = fts_thp_ic_write_interfaces(SET_SC_SCAN_EN_TYPE, value, value_len);
        break;
    case IC_MODE_12:
        ret = fts_thp_ic_write_interfaces(SET_MC_CALIBRATION_EN_TYPE, value, value_len);
        break;
    case IC_MODE_13:
        ret = fts_thp_ic_write_interfaces(SET_SC_CALIBRATION_EN_TYPE, value, value_len);
        break;
    case IC_MODE_14:
        ret = fts_thp_ic_write_interfaces(SET_LINE_SHIRT_EN_TYPE, value, value_len);
        break;
    case IC_MODE_15:
        ret = fts_thp_ic_write_interfaces(SET_INT_STATE_TYPE, value, value_len);
        break;
    case IC_MODE_16:
        ret = fts_thp_ic_write_interfaces(SET_BASE_REFRESH_EN_TYPE, value, value_len);
        break;
    case IC_MODE_17:
        ret = fts_thp_ic_write_interfaces(SET_FRAME_DATA_TYPE_TYPE, value, value_len);
        break;
    case IC_MODE_18:
        ret = fts_thp_ic_write_interfaces(SET_GAME_MODE_EN_TYPE, value, value_len);
        break;
    case IC_MODE_19:
        ret = fts_thp_ic_write_interfaces(SET_CHARGING_STATUS_EN_TYPE, value, value_len);
        break;
    //sync with O16U
    // case IC_MODE_20:
    //  ret = fts_thp_ic_write_interfaces(SET_TOUCH_IC_RESET_EN_TYPE, value, value_len);
    //  break;
    case IC_MODE_21:
        ret = fts_thp_ic_write_interfaces(SET_GESTURE_EN_TYPE, value, value_len);
        break;
    case IC_MODE_22:
        ret = fts_thp_ic_write_interfaces(SET_CHLICK_GESTURE_EN_TYPE, value, value_len);
        break;
    case IC_MODE_23:
        ret = fts_thp_ic_write_interfaces(SET_DOUBLE_CHLICK_EN_TYPE, value, value_len);
        break;
    case IC_MODE_24:
        ret = fts_thp_ic_write_interfaces(SET_FLAG_BUF_TYPE, value, value_len);
        break;
    case IC_MODE_25:
        ret = fts_thp_ic_write_interfaces(SET_ACTIVE_STYLUS_PROTOCOL_TYPE, value, value_len);
        break;
    case IC_MODE_26:
        ret = fts_thp_ic_write_interfaces(ACTIVE_STYLUS_EN_TYPE, value, value_len);
        break;
    case IC_MODE_27:
        ret = fts_thp_ic_write_interfaces(ACTIVE_STYLUS_ONLY_EN_TYPE, value, value_len);
        break;
    case IC_MODE_28:
        ret = fts_thp_ic_write_interfaces(ACTIVE_STYLUS_TOUCH_SIMULTANEOUSLY_TYPE, value, value_len);
        break;
    case IC_MODE_29:
        ret = fts_thp_ic_write_interfaces(ACTIVE_STYLUS_SYNC_SUCESS_TYPE, value, value_len);
        break;
    case IC_MODE_30:
        ret = fts_thp_ic_write_interfaces(ACTIVE_STYLUS_GESTURE_MODE_TYPE, value, value_len);
        break;
    case IC_MODE_31:
        ret = fts_thp_ic_write_interfaces(SET_IC_RUN_STEP_TYPE, value, value_len);
        break;
    case IC_MODE_32:
        ret = fts_thp_ic_write_interfaces(SET_NULL_MODE_TYPE, value, value_len);
        break;
    case IC_MODE_33:
        ret = fts_thp_ic_write_interfaces(SET_IC_LOG_LEVEL_TYPE, value, value_len);
        break;
    case IC_MODE_34:
        ret = fts_thp_ic_write_interfaces(SET_IC_CALIBRATEION_TYPE, value, value_len);
        break;
    case IC_MODE_35:
        ret = fts_thp_ic_write_interfaces(SET_IC_SELF_TEST_TYPE, value, value_len);
        break;
    case IC_MODE_36:
        ret = fts_thp_ic_write_interfaces(SET_IC_SOFT_RETEST_TYPE, value, value_len);
        break;
    case IC_MODE_37:
        ret = fts_thp_ic_write_interfaces(SET_SCAN_SLOPE_TYPE, value, value_len);
        break;
    case IC_MODE_38:
        ret = fts_thp_ic_write_interfaces(SET_SCAN_VOLTAGE_TYPE, value, value_len);
        break;
    case IC_MODE_39:
        ret = fts_thp_ic_write_interfaces(SET_SCAN_NUM_TYPE, value, value_len);
        break;
    case IC_MODE_40:
        ret = fts_thp_ic_write_interfaces(SET_SCAN_FREQ_NUM_TYPE, value, value_len);
        break;
    case IC_MODE_41:
        ret = fts_thp_ic_write_interfaces(SET_IC_WORK_MODE_TYPE, value, value_len);
        break;
    case IC_MODE_42:
        ret = fts_thp_ic_write_interfaces(SET_FILTER_LEVEL_TYPE, value, value_len);
        break;
    case IC_MODE_43:
        ret = fts_thp_ic_write_interfaces(SET_RAW_TYPE_TYPE, value, value_len);
        break;
    case IC_MODE_44:
        ret = fts_thp_ic_write_interfaces(SET_OPEN_TRANSPORT_MODE_TYPE, value, value_len);
        break;
    case IC_MODE_45:
        ret = fts_thp_ic_write_interfaces(SET_CRC_EN_TYPE, value, value_len);
        break;
    case IC_MODE_46:
        ret = fts_thp_ic_write_interfaces(0x02, value, value_len);
        break;
    case IC_MODE_47:
        ret = fts_thp_ic_write_interfaces(0x02, value, value_len);
        break;
    case IC_MODE_48:
        ret = fts_thp_ic_write_interfaces(0x02, value, value_len);
        break;
    default:
        break;
    }
    return ret;
}

int fts_htc_ic_getModeValue(common_data_t *common_data)
{
    int mode = common_data->mode;
    u8 *value = (u8 *) common_data->data_buf;
    /* s32 *value = common_data->data_buf; */
    int value_len = common_data->data_len;

    /* addr = ts->mmap->EVENT_BUF_ADDR;//addr supported by fw */
    FTS_INFO("mode:%d, value:%s, value_len:%d", mode, value, value_len);
    if (mode < 3000) {
        FTS_ERROR("mode is error!!\n");
        return -1;
    }
    htc_ic_mode = mode;
    /* addr */
    switch (mode) {
    case IC_MODE_0:
        fts_thp_ic_read_interfaces(SET_IDLE_THD_TYPE, value, value_len);
        break;
    case IC_MODE_1:
        fts_thp_ic_read_interfaces(SET_IDLE_RATE_TYPE, value, value_len);
        break;
    case IC_MODE_2:
        fts_thp_ic_read_interfaces(SET_ENTER_SLEEP_MODE_TYPE, value, value_len);
        break;
    case IC_MODE_3:
        fts_thp_ic_read_interfaces(SET_VSYNC_EN_TYPE, value, value_len);
        break;
    case IC_MODE_4:
        fts_thp_ic_read_interfaces(SET_HSYNC_EN_TYPE, value, value_len);
        break;
    case IC_MODE_5:
        fts_thp_ic_read_interfaces(SET_FOD_EN_TYPE, value, value_len);
        break;
    case IC_MODE_6:
        fts_thp_ic_read_interfaces(SET_REPORT_RATE_TYPE, value, value_len);
        break;
    case IC_MODE_7:
        fts_thp_ic_read_interfaces(SET_SCAN_FREQ_TYPE, value, value_len);
        break;
    case IC_MODE_8:
        fts_thp_ic_read_interfaces(SET_SCAN_FREQ_HOPPING_EN_TYPE, value, value_len);
        break;
    case IC_MODE_9:
        fts_thp_ic_read_interfaces(SET_AFE_EN_TYPE, value, value_len);
        break;
    case IC_MODE_10:
        fts_thp_ic_read_interfaces(SET_MC_SCAN_EN_TYPE, value, value_len);
        break;
    case IC_MODE_11:
        fts_thp_ic_read_interfaces(SET_SC_SCAN_EN_TYPE, value, value_len);
        break;
    case IC_MODE_12:
        fts_thp_ic_read_interfaces(SET_MC_CALIBRATION_EN_TYPE, value, value_len);
        break;
    case IC_MODE_13:
        fts_thp_ic_read_interfaces(SET_SC_CALIBRATION_EN_TYPE, value, value_len);
        break;
    case IC_MODE_14:
        fts_thp_ic_read_interfaces(SET_LINE_SHIRT_EN_TYPE, value, value_len);
        break;
    case IC_MODE_15:
        fts_thp_ic_read_interfaces(SET_INT_STATE_TYPE, value, value_len);
        break;
    case IC_MODE_16:
        fts_thp_ic_read_interfaces(SET_BASE_REFRESH_EN_TYPE, value, value_len);
        break;
    case IC_MODE_17:
        fts_thp_ic_read_interfaces(SET_FRAME_DATA_TYPE_TYPE, value, value_len);
        break;
    case IC_MODE_18:
        fts_thp_ic_read_interfaces(SET_GAME_MODE_EN_TYPE, value, value_len);
        break;
    case IC_MODE_19:
        fts_thp_ic_read_interfaces(SET_CHARGING_STATUS_EN_TYPE, value, value_len);
        break;
    //sync with O16U
    // case IC_MODE_20:
    //  fts_thp_ic_read_interfaces(SET_TOUCH_IC_RESET_EN_TYPE, value, value_len);
    //  break;
    case IC_MODE_21:
        fts_thp_ic_read_interfaces(SET_GESTURE_EN_TYPE, value, value_len);
        break;
    case IC_MODE_22:
        fts_thp_ic_read_interfaces(SET_CHLICK_GESTURE_EN_TYPE, value, value_len);
        break;
    case IC_MODE_23:
        fts_thp_ic_read_interfaces(SET_DOUBLE_CHLICK_EN_TYPE, value, value_len);
        break;
    case IC_MODE_24:
        fts_thp_ic_read_interfaces(SET_FLAG_BUF_TYPE, value, value_len);
        break;
    case IC_MODE_25:
        fts_thp_ic_read_interfaces(SET_ACTIVE_STYLUS_PROTOCOL_TYPE, value, value_len);
        break;
    case IC_MODE_26:
        fts_thp_ic_read_interfaces(ACTIVE_STYLUS_EN_TYPE, value, value_len);
        break;
    case IC_MODE_27:
        fts_thp_ic_read_interfaces(ACTIVE_STYLUS_ONLY_EN_TYPE, value, value_len);
        break;
    case IC_MODE_28:
        fts_thp_ic_read_interfaces(ACTIVE_STYLUS_TOUCH_SIMULTANEOUSLY_TYPE, value, value_len);
        break;
    case IC_MODE_29:
        fts_thp_ic_read_interfaces(ACTIVE_STYLUS_SYNC_SUCESS_TYPE, value, value_len);
        break;
    case IC_MODE_30:
        fts_thp_ic_read_interfaces(ACTIVE_STYLUS_GESTURE_MODE_TYPE, value, value_len);
        break;
    case IC_MODE_31:
        fts_thp_ic_read_interfaces(SET_IC_RUN_STEP_TYPE, value, value_len);
        break;
    case IC_MODE_32:
        fts_thp_ic_read_interfaces(SET_NULL_MODE_TYPE, value, value_len);
        break;
    case IC_MODE_33:
        fts_thp_ic_read_interfaces(SET_IC_LOG_LEVEL_TYPE, value, value_len);
        break;
    case IC_MODE_34:
        fts_thp_ic_read_interfaces(SET_IC_CALIBRATEION_TYPE, value, value_len);
        break;
    case IC_MODE_35:
        fts_thp_ic_read_interfaces(SET_IC_SELF_TEST_TYPE, value, value_len);
        break;
    case IC_MODE_36:
        fts_thp_ic_read_interfaces(SET_IC_SOFT_RETEST_TYPE, value, value_len);
        break;
    case IC_MODE_37:
        fts_thp_ic_read_interfaces(SET_SCAN_SLOPE_TYPE, value, value_len);
        break;
    case IC_MODE_38:
        fts_thp_ic_read_interfaces(SET_SCAN_VOLTAGE_TYPE, value, value_len);
        break;
    case IC_MODE_39:
        fts_thp_ic_read_interfaces(SET_SCAN_NUM_TYPE, value, value_len);
        break;
    case IC_MODE_40:
        fts_thp_ic_read_interfaces(SET_SCAN_FREQ_NUM_TYPE, value, value_len);
        break;
    case IC_MODE_41:
        fts_thp_ic_read_interfaces(SET_IC_WORK_MODE_TYPE, value, value_len);
        break;
    case IC_MODE_42:
        fts_thp_ic_read_interfaces(SET_FILTER_LEVEL_TYPE, value, value_len);
        break;
    case IC_MODE_43:
        fts_thp_ic_read_interfaces(SET_RAW_TYPE_TYPE, value, value_len);
        break;
    case IC_MODE_44:
        fts_thp_ic_read_interfaces(SET_OPEN_TRANSPORT_MODE_TYPE, value, value_len);
        break;
    case IC_MODE_45:
        fts_thp_ic_read_interfaces(SET_CRC_EN_TYPE, value, value_len);
        break;
    case IC_MODE_46:
        fts_thp_ic_read_interfaces(0x02, value, value_len);
        break;
    case IC_MODE_47:
        fts_thp_ic_read_interfaces(0x02, value, value_len);
        break;
    case IC_MODE_48:
        fts_thp_ic_read_interfaces(0x02, value, value_len);
        break;
    case IC_MODE_49:
        fts_thp_ic_read_interfaces(SET_TOUCH_IC_INFO_TYPE, value, value_len);
        break;
    default:
        break;
    }
    return 0;
}

static int fts_log_level_control(int value)
{
    if (!fts_data) {
        FTS_ERROR("fts data is null");
        return -1;
    }
    FTS_INFO("debug level: %d", value);
    debug_log_level = value;

#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    if (!(fts_data->debug_mode & (DEBUG_MODE0 | DEBUG_MODE1))) {
#endif
#ifdef FOCAL_SUPPORT_FOD_DEBUG
    if (debug_log_level >= FTS_LOG_DEBUG) {
        fts_data->touch_fod_size = FTS_GES_READ_FOD_LEN;
    } else {
        fts_data->touch_fod_size = FTS_FOD_BUF_LEN;
    }
    FTS_INFO("fts_data->touch_fod_size %d", fts_data->touch_fod_size);
#endif
#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    }
#endif

    return value;
}

/*****************************************************************************
 *  Name: fts_lockdown_info_read
 *  Brief: Read lockdown information for hardware operation interface
 *  Input: lockdown_info - buffer to store lockdown info
 *  Output:
 *  Return: 0-success, otherwise fail
 *****************************************************************************/
static int fts_lockdown_info_read(u8 lockdown_info[8])
{
    int ret = 0;

    if (!fts_data) {
        FTS_ERROR("fts_data is NULL");
        return -EINVAL;
    }

    /* Get lockdown information */
    ret = fts_get_lockdown_information(fts_data);
    if (ret < 0) {
        FTS_ERROR("get lockdown information fail, ret=%d", ret);
        return ret;
    }

    /* Copy lockdown info to output buffer */
    memcpy(lockdown_info, fts_data->lockdown_info, 8); //FTS_LOCKDOWN_INFO_SIZE

    return 0;
}


void fts_init_xiaomi_touchfeature_v3(struct fts_ts_data *ts_data)
{
    /* hardware_param */
    hardware_param.x_resolution = fts_get_x_resolution();
    hardware_param.y_resolution = fts_get_y_resolution();
    hardware_param.rx_num = fts_get_rx_num();
    hardware_param.tx_num = fts_get_tx_num();
    hardware_param.super_resolution_factor = fts_get_super_resolution_factor(ts_data);
#ifdef TOUCH_DUMP_TIC_SUPPORT
    hardware_param.frame_data_page_size = 2;
#else  /* TOUCH_DUMP_TIC_SUPPORT */
    hardware_param.frame_data_page_size = 1;
#endif /* TOUCH_DUMP_TIC_SUPPORT */
    hardware_param.frame_data_buf_size = 10;
    hardware_param.raw_data_page_size = 5;
    hardware_param.raw_data_buf_size = 5;
    memset(hardware_param.config_file_name, 0, 64);
    memcpy(hardware_param.config_file_name, HTC_PROJECT_CFG_NAME, strlen(HTC_PROJECT_CFG_NAME));
    memset(hardware_param.driver_version, 0, 64);
    memcpy(hardware_param.driver_version, FOCAL_DRIVER_VERSION, strlen(FOCAL_DRIVER_VERSION));
    /* save lockdown type: u8 */
    /* Initialize lockdown_info array */
    memset(fts_data->lockdown_info, 0, FTS_LOCKDOWN_INFO_SIZE);

    /* hardware_operation */
    memset(&hardware_operation, 0, sizeof(hardware_operation_t));
    hardware_operation.ic_self_test = fts_ic_self_test;
    hardware_operation.ic_data_collect = fts_ic_data_collect;
    hardware_operation.ic_get_lockdown_info = fts_lockdown_info_read;
    hardware_operation.ic_get_fw_version = fts_fw_version_read;
    hardware_operation.ic_resume_suspend = fts_resume_suspend;
    hardware_operation.ic_set_charge_state = fts_set_charge_state;
    hardware_operation.ic_switch_mode = fts_ic_switch_mode;
    hardware_operation.cmd_update_func = fts_game_mode_update;
    hardware_operation.set_mode_value = fts_set_cur_value;
    hardware_operation.set_mode_long_value = NULL;
    hardware_operation.get_mode_value = fts_get_mode_value;
    hardware_operation.get_mode_all = fts_get_mode_all;
    hardware_operation.reset_mode = fts_reset_mode;

    hardware_operation.palm_sensor_write = fts_palm_sensor_write;
    hardware_operation.touch_log_level_control_v2 = fts_log_level_control;
#ifdef TOUCH_THP_SUPPORT
    FTS_INFO("enable thp");
    hardware_operation.enable_touch_raw = fts_enable_touch_raw;
    fts_data->enable_touch_raw = true;
#ifdef TOUCH_DUMP_TIC_SUPPORT
    fts_data->dump_type = DUMP_OFF;
    fts_data->force_tic_dump = false;
#endif /* TOUCH_DUMP_TIC_SUPPORT */
#endif /* TOUCH_THP_SUPPORT */

    /* use raw interface */
    hardware_operation.panel_vendor_read = fts_panel_vendor_read;
    hardware_operation.panel_color_read = fts_panel_color_read;
    hardware_operation.panel_display_read = fts_panel_display_read;
    hardware_operation.touch_vendor_read = fts_touch_vendor_read;

    hardware_operation.get_touch_ic_buffer = NULL; /* need to do, specific details can refer to fts_cmd_fifo_get@m1/m2/m3 */
    hardware_operation.touch_doze_analysis = fts_touch_doze_analysis;
    hardware_operation.htc_ic_setModeValue = fts_htc_ic_setModeValue;
    hardware_operation.htc_ic_getModeValue = fts_htc_ic_getModeValue;

#ifdef TOUCH_FOD_SUPPORT
    hardware_operation.xiaomi_touch_fod_test = fts_xiaomi_touch_fod_test;
#endif
#if defined(TOUCH_THERMAL_TEMPERATURE) && !defined(CONFIG_FACTORY_BUILD)
    hardware_operation.set_thermal_temp = fts_set_thermal_temp;
#else
    hardware_operation.set_thermal_temp = NULL;
#endif

#ifdef CONFIG_FACTORY_BUILD
    hardware_operation.fac_dt2w_test = fts_fac_dt2w_test;
#endif

    /* init struct touchmode for reg setting */
    fts_init_touchmode_data(ts_data);

    register_touch_panel(ts_data->dev, TOUCH_ID, &hardware_param, &hardware_operation);

    xiaomi_register_panel_notifier(ts_data->dev, TOUCH_ID, PANEL_EVENT_NOTIFICATION_PRIMARY,
                                   PANEL_EVENT_NOTIFIER_CLIENT_PRIMARY_TOUCH);

    // To adapt
    // if (ts_data->dev->of_node)
    //  init_touch_irq(0, ts_data->dev->of_node);
    // else
    //  FTS_INFO("failed to init touch irq");
}

#endif

static void set_touch_mode(int mode, int value)
{
    int touch_mode[Touch_Mode_NUM] = {0};
    long update_mode_mask = 0;
    if (mode < 0 || mode >= Touch_Mode_NUM || value < 0)
        return;
    touch_mode[mode] = value;
    update_mode_mask |= 1 << mode;
    driver_update_touch_mode(TOUCH_ID, touch_mode, update_mode_mask);
}

#ifdef TOUCH_THP_SUPPORT
void fts_thp_signal_work(struct work_struct *work)
{
    struct fts_ts_data *ts_data = container_of(work, struct fts_ts_data, thp_signal_work.work);

    if (!ts_data) {
        FTS_ERROR("core data not init");
        return;
    }
    if (!ts_data->enable_touch_raw) {
        FTS_INFO("not enable touch raw");
        return;
    }
#ifdef CONFIG_FACTORY_BUILD
    {
        int fod_en = 1;
        FTS_INFO("notify fod enable to hal");
        add_common_data_to_buf(0, SET_CUR_VALUE, Touch_Fod_Enable, 1, &fod_en);
    }
#endif
}
#endif

int fts_ts_probe_entry(struct fts_ts_data *ts_data)
{
    int ret = 0;
    int pdata_size = sizeof(struct fts_ts_platform_data);

    FTS_VERBOSE("Enter");
    FTS_ALWAYS("%s", FTS_DRIVER_VERSION);
    fts_data = ts_data;
    ts_data->pdata = kzalloc(pdata_size, GFP_KERNEL);
    if (!ts_data->pdata) {
        FTS_ERROR("allocate memory for platform_data fail");
        return -ENOMEM;
    }

    if (ts_data->dev->of_node) {
        ret = fts_parse_dt(ts_data->dev, ts_data->pdata);
        if (ret) {
            FTS_ERROR("device-tree parse fail");
        }
    } else {
        if (ts_data->dev->platform_data) {
            memcpy(ts_data->pdata, ts_data->dev->platform_data, pdata_size);
        } else {
            FTS_ERROR("platform_data is null");
            return -ENODEV;
        }
    }

    ts_data->ts_workqueue = create_singlethread_workqueue("fts_wq");
    if (!ts_data->ts_workqueue) {
        FTS_ERROR("create fts workqueue fail");
    }

    spin_lock_init(&ts_data->irq_lock);
    mutex_init(&ts_data->cmd_update_mutex);
    mutex_init(&ts_data->report_mutex);
    mutex_init(&ts_data->bus_lock);
    init_waitqueue_head(&ts_data->ts_waitqueue);

#ifdef FTS_TOUCHSCREEN_FOD
    mutex_init(&ts_data->fod_mutex);
    // ts_data->fod_status = -1;
#endif
    ts_data->report_rate_status = 240;
    /* Init communication interface */
    ret = fts_bus_init(ts_data);
    if (ret) {
        FTS_ERROR("bus initialize fail");
        goto err_bus_init;
    }

    ret = fts_input_init(ts_data);
    if (ret) {
        FTS_ERROR("input initialize fail");
        goto err_input_init;
    }

    ret = fts_buffer_init(ts_data);
    if (ret) {
        FTS_ERROR("buffer init fail");
        goto err_buffer_init;
    }

    ret = fts_gpio_configure(ts_data);
    if (ret) {
        FTS_ERROR("failed init gpio");
        goto err_gpio_config;
    }

#if FTS_POWER_SOURCE_CUST_EN
    ret = fts_power_source_init(ts_data);
    if (ret) {
        FTS_ERROR("fail to init power(regulator)");
        goto err_power_init;
    }
#endif

#if (!FTS_CHIP_IDC)
    /* fts_reset_proc(200); */
    usleep_range(1550, 1650);
    ret = gpio_direction_output(ts_data->pdata->reset_gpio, 1);
    if (ret) {
        FTS_ERROR("set gpio reset to high failed");
    }
    msleep(100);
#endif

    ret = fts_get_ic_information(ts_data);
    if (ret) {
        FTS_ERROR("not focal IC, unregister driver");
        goto err_irq_req;
    }

    ret = fts_create_apk_debug_channel(ts_data);
    if (ret) {
        FTS_ERROR("create apk debug node fail");
    }

    ret = fts_create_sysfs(ts_data);
    if (ret) {
        FTS_ERROR("create sysfs node fail");
    }

#ifdef TPDEBUG_IN_D
    ts_data->tpdbg_dentry = debugfs_create_dir("tp_debug", NULL);
    if (IS_ERR_OR_NULL(ts_data->tpdbg_dentry))
        FTS_ERROR("create tp_debug dir fail");

    if (IS_ERR_OR_NULL(debugfs_create_file("switch_state", 0660,
                                           ts_data->tpdbg_dentry, ts_data, &tpdbg_operations)))
        FTS_ERROR("create switch_state fail");
#else
    ret = fts_proc_init();
    if (ret)
        FTS_ERROR("create debug proc failed");
#endif

    ret = fts_point_report_check_init(ts_data);
    if (ret) {
        FTS_ERROR("init point report check fail");
    }

    ret = fts_ex_mode_init(ts_data);
    if (ret) {
        FTS_ERROR("init glove/cover/charger fail");
    }

    ret = fts_gesture_init(ts_data);
    if (ret) {
        FTS_ERROR("init gesture fail");
    }

#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    mutex_init(&ts_data->debug_mutex);
    INIT_DELAYED_WORK(&ts_data->gesture_debug_work, fts_gesture_debug_work_func);
    INIT_WORK(&ts_data->volkey_work, fts_volkey_work_func);
    ts_data->volkey_target_mode = DEBUG_MODE0;
    ts_data->gesture_debug_interval_ms = FTS_GES_DEBUG_DEFAULT_INTERVAL_MS;
    ts_data->gesture_debug_thread_running = false;
    ts_data->volkey_seq_idx = 0;
    ts_data->volkey_last_jiffies = 0;
    ts_data->volkey_handler_registered = false;
    ts_data->touch_fod_size = FTS_GES_DEBUG_MODE01_LEN;
    if (fts_volkey_handler_register(ts_data) < 0)
        FTS_ERROR("volkey handler register failed");
#endif

#ifdef CONFIG_FACTORY_BUILD
    set_touch_mode(Touch_Fod_Enable, 1);
    fts_data->test_state = false;
#else
    set_touch_mode(Touch_Fod_Enable, 0);
#endif

#if FTS_TEST_EN
    ret = fts_test_init(ts_data);
    if (ret) {
        FTS_ERROR("init host test fail");
    }
#endif

    ret = fts_esdcheck_init(ts_data);
    if (ret) {
        FTS_ERROR("init esd check fail");
    }

    ret = fts_irq_registration(ts_data);
    if (ret) {
        FTS_ERROR("request irq failed");
        goto err_irq_req;
    }

    ret = fts_fwupg_init(ts_data);
    if (ret) {
        FTS_ERROR("init fw upgrade fail");
    }

    if (ts_data->fts_tp_class == NULL) {
#ifdef FTS_XIAOMI_TOUCHFEATURE
        /* ts_data->fts_tp_class = get_xiaomi_touch_class_common(); */
#else
        ts_data->fts_tp_class = class_create(THIS_MODULE, "touch");
#endif
        if (ts_data->fts_tp_class) {
            ts_data->fts_touch_dev = device_create(ts_data->fts_tp_class, NULL, 0x38, ts_data, "tp_dev");
            if (IS_ERR(ts_data->fts_touch_dev)) {
                FTS_ERROR("Failed to create device !\n");
                goto err_class_create;
            }
            dev_set_drvdata(ts_data->fts_touch_dev, ts_data);
        }
    }

#if defined(CONFIG_PM) && FTS_PATCH_COMERR_PM
    init_completion(&ts_data->pm_completion);
    ts_data->pm_suspend = false;
#endif
    ts_data->charger_status = -1;

    /* fts_init_xiaomi_touchfeature_v3 in fw_upgrade_work */
    fts_init_xiaomi_touchfeature_v3(ts_data);
    // fts_enable_touch_raw(1);

    /* Read lockdown info once so sysfs nodes are populated early */
    ret = fts_lockdown_info_read(ts_data->lockdown_info);
    if (ret < 0)
        FTS_ERROR("init lockdown info fail, ret=%d", ret);

    FTS_VERBOSE("Exit");
    return 0;

err_class_create:
    class_destroy(ts_data->fts_tp_class);
    ts_data->fts_tp_class = NULL;

err_irq_req:
#if FTS_POWER_SOURCE_CUST_EN
err_power_init:
    fts_power_source_exit(ts_data, true);
#endif
    if (gpio_is_valid(ts_data->pdata->reset_gpio))
        gpio_free(ts_data->pdata->reset_gpio);
    if (gpio_is_valid(ts_data->pdata->irq_gpio))
        gpio_free(ts_data->pdata->irq_gpio);
err_gpio_config:
    kfree_safe(ts_data->touch_buf);
err_buffer_init:
    input_unregister_device(ts_data->input_dev);
#if FTS_PEN_EN
    input_unregister_device(ts_data->pen_dev);
#endif
err_input_init:
    if (ts_data->ts_workqueue)
        destroy_workqueue(ts_data->ts_workqueue);
err_bus_init:
    // To adapt
    // remove_touch_irq_boost(0);
    kfree_safe(ts_data->bus_tx_buf);
    kfree_safe(ts_data->bus_rx_buf);
    kfree_safe(ts_data->pdata);

    FTS_VERBOSE("Exit");
    return ret;
}

int fts_ts_remove_entry(struct fts_ts_data *ts_data)
{
    FTS_VERBOSE("Enter");

    fts_point_report_check_exit(ts_data);
    fts_release_apk_debug_channel(ts_data);
#ifdef TPDEBUG_IN_D
    debugfs_remove(ts_data->tpdbg_dentry);
#else  /* TPDEBUG_IN_D */
    fts_proc_remove();
#endif /* TPDEBUG_IN_D */
    fts_remove_sysfs(ts_data);
    fts_ex_mode_exit(ts_data);

    fts_fwupg_exit(ts_data);

#if FTS_TEST_EN
    fts_test_exit(ts_data);
#endif

    fts_esdcheck_exit(ts_data);

    fts_gesture_exit(ts_data);

#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    fts_volkey_handler_unregister(ts_data);
    cancel_work_sync(&ts_data->volkey_work);
    cancel_delayed_work_sync(&ts_data->gesture_debug_work);
    ts_data->gesture_debug_thread_running = false;
#endif

    free_irq(ts_data->irq, ts_data);

    input_unregister_device(ts_data->input_dev);
#if FTS_PEN_EN
    input_unregister_device(ts_data->pen_dev);
#endif

    if (ts_data->ts_workqueue)
        destroy_workqueue(ts_data->ts_workqueue);

    if (gpio_is_valid(ts_data->pdata->reset_gpio))
        gpio_free(ts_data->pdata->reset_gpio);

    if (gpio_is_valid(ts_data->pdata->irq_gpio))
        gpio_free(ts_data->pdata->irq_gpio);

    if (gpio_is_valid(ts_data->pdata->avdd_gpio))
        gpio_free(ts_data->pdata->avdd_gpio);

#if FTS_POWER_SOURCE_CUST_EN
    fts_power_source_exit(ts_data, false);
#endif

    kfree_safe(ts_data->touch_buf);
    kfree_safe(ts_data->pdata);
    kfree_safe(ts_data);

    FTS_VERBOSE("Exit");

    return 0;
}

#ifdef CONFIG_FACTORY_BUILD
static int fts_fac_dt2w_test(int value)
{
    struct fts_ts_data *ts_data = fts_data;

    if (value == 1) {
        FTS_INFO("factory dt2w test: enter");

        /* suspend ESD check to prevent interference with gesture mode */
        fts_esdcheck_suspend(ts_data);

        /*
         * Set driver state BEFORE power on & recovery, because
         * fts_gesture_recovery() checks gesture_support && suspended.
         */
        ts_data->gesture_status |= GESTURE_DOUBLETAP_EVENT;
        ts_data->gesture_cmd |= (1 << FTS_GESTURE_DOUBLETAP);
        ts_data->gesture_support = ENABLE;
        ts_data->fac_dt2w_testing = true;
        update_fac_dt2w_result(0);

        /* power on + RST, same sequence as factory resume path */
        fts_power_source_ctrl(ts_data, ENABLE);
        fts_reset_proc(50);

        /*
         * After factory power-off + power-on + reset, the IC firmware may
         * not be running (IC stays in boot mode). Must follow the same
         * recovery sequence as fts_ts_resume() factory path:
         *   1. fts_recover_after_reset() - wait for IC ready (chip id)
         *   2. fts_enter_normal_fw() - check FW, re-download if needed
         *   3. fts_tp_state_recovery() - restore gesture mode registers
         */
        fts_recover_after_reset();
        fts_enter_normal_fw();
        fts_tp_state_recovery(ts_data);

        /*
         * Clear pm_suspend so IRQ handler won't block on pm_completion.
         * System is in suspend but we need IRQ to be processed immediately.
         */
#if defined(CONFIG_PM) && FTS_PATCH_COMERR_PM
        ts_data->pm_suspend = false;
        complete(&ts_data->pm_completion);
#endif

        /*
         * Delay to let IC fully enter gesture low-power mode and
         * stabilize INT pin before enabling IRQ, avoiding spurious IRQ.
         */
        msleep(20);

        /* enable IRQ + IRQ wakeup */
        fts_irq_enable();
        if (!ts_data->irq_wake) {
            enable_irq_wake(ts_data->irq);
            ts_data->irq_wake = true;
        }

        FTS_INFO("factory dt2w test: ready, waiting for double tap...");
        return 0;

    } else if (value == 0) {
        FTS_INFO("factory dt2w test: exit");

        /* clear test flag */
        ts_data->fac_dt2w_testing = false;

        /* disable IRQ wakeup + disable IRQ */
        if (ts_data->irq_wake) {
            disable_irq_wake(ts_data->irq);
            ts_data->irq_wake = false;
        }
        fts_irq_disable();

        /* clear gesture state */
        ts_data->gesture_status &= ~GESTURE_DOUBLETAP_EVENT;
        ts_data->gesture_cmd &= ~(1 << FTS_GESTURE_DOUBLETAP);
        ts_data->gesture_support = DISABLE;

        /* IC enters sleep mode, then power off to restore factory state */
        fts_write_reg(FTS_REG_GESTURE_EN, DISABLE);
        fts_write_reg(FTS_REG_POWER_MODE, FTS_REG_POWER_MODE_SLEEP);
        fts_power_source_ctrl(ts_data, DISABLE);

        /*
         * Do NOT resume ESD check here. The IC is powered off, same as
         * the original factory screen-off state where ESD was suspended.
         * ESD will be resumed by fts_ts_resume() when screen turns on.
         */

        /* reset result node */
        update_fac_dt2w_result(0);

        FTS_INFO("factory dt2w test: exited, IC powered off");
        return 0;
    }

    return -EINVAL;
}
#endif

static void fts_gesture_before_suspend(struct fts_ts_data *ts_data)
{
    int ret = 0;
    //THP方案 CF 寄存器
    //[bit0]=1: FW FOD 跑在手势模式，[bit0]=0: FW FOD 跑在亮屏模式
    //[bit1]=1: FOD 使能，[bit1]=0: FOD 关闭
    if (ts_data->gesture_status & GESTURE_LONGPRESS_EVENT) {
        ret = fts_fod_reg_write(FTS_REG_GESTURE_FOD_ON, true);
        // CF bit0 在 下面 fts_gesture_suspend 函数中设置
        if (ret < 0)
            FTS_ERROR("fts_fod_reg_write failed");
    }

    FTS_INFO("gesture_support: %d, poweroff_on_sleep: %d ", ts_data->gesture_support, ts_data->poweroff_on_sleep);
    if (ts_data->gesture_support && !ts_data->poweroff_on_sleep)
        fts_gesture_suspend(ts_data);
    else {
        FTS_INFO("make TP enter into sleep mode");
        ts_data->poweroff_on_sleep = true;
        fts_irq_disable();
        if (ts_data->irq_wake) {
            if (disable_irq_wake(ts_data->irq))
                FTS_ERROR("disable_irq_wake(irq:%d) fail", ts_data->irq);
            ts_data->irq_wake = false;
        }

        ret = fts_write_reg(FTS_REG_POWER_MODE, FTS_REG_POWER_MODE_SLEEP);
        if (ret < 0)
            FTS_ERROR("failed send sleep cmd, ret=%d", ret);
    }
}

static int fts_ts_suspend(struct device *dev)
{
    struct fts_ts_data *ts_data = fts_data;

    FTS_INFO("Enter: gesture_support=%d, gesture_status=0x%x, gesture_cmd=0x%x, debug_mode=0x%x",
             ts_data->gesture_support, ts_data->gesture_status,
             ts_data->gesture_cmd, ts_data->debug_mode);
    if (ts_data->suspended) {
        FTS_INFO("Already in suspend state");
        return 0;
    }
    if (ts_data->fw_loading) {
        FTS_WARNING("fw upgrade in process, can't suspend");
        return 0;
    }

#ifdef FTS_XIAOMI_TOUCHFEATURE
    if (ts_data->palm_sensor_switch) {
        FTS_INFO("palm sensor ON, switch to OFF");
        update_palm_sensor_value(0);
        fts_palm_on(ts_data, false);
    }
#endif

    fts_esdcheck_suspend(ts_data);

#if FTS_FOD_EN
    if (ts_data->fod_mode) {
        fts_fod_suspend(ts_data);
        ts_data->need_work_in_suspend = true;
    }
#endif

#ifdef CONFIG_FACTORY_BUILD
    ts_data->poweroff_on_sleep = true;
#endif

    fts_gesture_before_suspend(ts_data);
#ifdef CONFIG_FACTORY_BUILD
    FTS_INFO("[%s] factory disable power", __func__);
    fts_power_source_ctrl(ts_data, DISABLE);
#endif

    fts_release_all_finger();
    ts_data->suspended = true;

#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    if ((ts_data->debug_mode & DEBUG_MODE2) &&
        !ts_data->gesture_debug_thread_running) {
        ts_data->gesture_debug_thread_running = true;
        schedule_delayed_work(&ts_data->gesture_debug_work,
            msecs_to_jiffies(ts_data->gesture_debug_interval_ms));
    }
    /* reset volume-key sequence state on each suspend */
    ts_data->volkey_seq_idx = 0;
#endif

    FTS_INFO("Exit");
    return 0;
}

static int fts_ts_resume(struct device *dev)
{
    /* u8 id = 0; */
    /* int i = 0; */
    struct fts_ts_data *ts_data = fts_data;
    FTS_INFO("Enter: gesture_support=%d, gesture_status=0x%x, debug_mode=0x%x",
             ts_data->gesture_support, ts_data->gesture_status, ts_data->debug_mode);
    if (!ts_data->suspended) {
        FTS_DEBUG("Already in awake state");
        return 0;
    }

#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    cancel_work_sync(&ts_data->volkey_work);
    cancel_delayed_work_sync(&ts_data->gesture_debug_work);
    ts_data->gesture_debug_thread_running = false;
    ts_data->volkey_seq_idx = 0;
#endif

    ts_data->suspended = false;
#ifndef CONFIG_FACTORY_BUILD
#ifdef FTS_TOUCHSCREEN_FOD
    FTS_INFO("finger_in_fod:%d fod_finger_skip:%d\n", ts_data->finger_in_fod, ts_data->fod_finger_skip);
    if (!ts_data->finger_in_fod && !ts_data->fod_finger_skip) {
        FTS_INFO("resume reset");
        fts_reset_proc(40);
        fts_recover_after_reset();
        fts_release_all_finger();
    }
#endif
#else
    FTS_INFO("[%s] factory enable power.", __func__);
    fts_power_source_ctrl(ts_data, ENABLE);
#endif
    if (!ts_data->ic_info.is_incell) {
#ifdef CONFIG_FACTORY_BUILD
        fts_reset_proc(40);
        fts_recover_after_reset();
        fts_release_all_finger();
#endif
    }

    fts_enter_normal_fw();

    if (ts_data->rst_pin_mode == RST_PIN_DEFAULT) {
        if (ft3685g_rst_test())
            ts_data->rst_pin_mode = RST_PIN_OK;
        else
            ts_data->rst_pin_mode = RST_PIN_OPEN;
    }

#if FTS_FOD_EN
    if (ts_data->fod_mode) {
        fts_fod_resume(ts_data);
    }
#endif

    fts_ex_mode_recovery(ts_data);
    fts_esdcheck_resume(ts_data);
#ifdef FTS_XIAOMI_TOUCHFEATURE
    if (ts_data->palm_sensor_switch) {
        fts_palm_on(ts_data, true);
        FTS_INFO("palm sensor OFF, switch to ON");
    }
#endif
    /* enable charger mode */
    if (ts_data->charger_status)
        fts_charger_on(ts_data, ts_data->charger_status);
    if (!ts_data->poweroff_on_sleep && (ts_data->gesture_support || ts_data->finger_in_fod))
        fts_gesture_resume(ts_data);
    else
        fts_write_reg(FTS_REG_GESTURE_EN, DISABLE);
    fts_irq_enable();
    ts_data->poweroff_on_sleep = false;
    FTS_INFO("Exit");
    return 0;
}
