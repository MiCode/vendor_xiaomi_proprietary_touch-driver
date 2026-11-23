/*
 *
 * FocalTech TouchScreen driver.
 *
 * Copyright (c) 2012-2020, Focaltech Ltd. All rights reserved.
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
 * File Name: focaltech_core.h
 *
 * Author: Focaltech Driver Team
 *
 * Created: 2016-08-08
 *
 * Abstract:
 *
 * Reference:
 *
 *****************************************************************************/

#ifndef __LINUX_FOCALTECH_CORE_H__
#define __LINUX_FOCALTECH_CORE_H__
#pragma once
/*****************************************************************************
 * Included header files
 *****************************************************************************/
#include <linux/kernel.h>
#include <linux/device.h>
#include <linux/i2c.h>
#include <linux/spi/spi.h>
#include <linux/input.h>
#include <linux/input/mt.h>
#include <linux/interrupt.h>
#include <linux/irq.h>
#include <linux/delay.h>
#include <linux/slab.h>
#include <linux/vmalloc.h>
#include <linux/of_gpio.h>
#include <linux/gpio.h>
#include <linux/regulator/consumer.h>
#include <linux/uaccess.h>
#include <linux/firmware.h>
#include <linux/debugfs.h>
#include <linux/mutex.h>
#include <linux/workqueue.h>
#include <linux/wait.h>
#include <linux/time.h>
#include <linux/jiffies.h>
#include <linux/fs.h>
#include <linux/proc_fs.h>
#include <linux/version.h>
#include <linux/types.h>
#include <linux/sched.h>
#include <linux/kthread.h>
#include <linux/pm_qos.h>
#include <linux/dma-mapping.h>
#include <linux/rtc.h>
#include <linux/time.h>
#include <linux/time64.h>
#include "focaltech_common.h"
#include "../../xiaomi/xiaomi_touch_type_common.h"
#include "../../xiaomi/xiaomi_touch.h"
#include "./focaltech_test/focaltech_test.h"

/*****************************************************************************
 * Private constant and macro definitions using #define
 *****************************************************************************/

#define FTS_DRIVER_NAME                     "fts_ts"

#define TOUCH_DUMP_TIC_SUPPORT              1 /* 稳定版及封包需要关闭此宏 */
#define FOCAL_SUPPORT_FOD_DEBUG             1 /* 稳定版及封包需要关闭此宏 */
#define FOCAL_GESTURE_DEBUG_SUPPORT         1 /* 灭屏手势debug功能,稳定版需关闭 */

#define TX_NUM                              18
#define RX_NUM                              39

#define ROW_NUM_MAX                         20
#define COL_NUM_MAX                         41
#define DEBUG_BUF_SIZE                      48
#define RESERVES_BIG_BUF_SIZE               8

#define ROW_NUM_CURRENT_POS                 18
#define COL_NUM_CURRENT_POS                 39

#define RAW_MAX_SIZE                        ((ROW_NUM_MAX + 2) * COL_NUM_MAX + (ROW_NUM_MAX + 2 + COL_NUM_MAX) * 2)
#define FRAME_MAX_SIZE                      (64 + RAW_MAX_SIZE * 2 + 200 + 800) // (64 + RAW_MAX_SIZE * 2 + 48 + 8)

#define RESERVES_TOUCH_DATA_SIZE            (RAW_MAX_SIZE - ((ROW_NUM_CURRENT_POS + 2) * COL_NUM_CURRENT_POS + (ROW_NUM_CURRENT_POS + 2 + COL_NUM_CURRENT_POS) * 2))

#define FTS_MAX_POINTS_SUPPORT              10 /* constant value, can't be changed */
#define FTS_MAX_KEYS                        4
#define FTS_KEY_DIM                         10
#define FTS_COORDS_ARR_SIZE                 4
#define FTS_ONE_TCH_LEN                     6
#define FTS_TOUCH_DATA_LEN                  FRAME_MAX_SIZE

#define FTS_ONE_TCH_LEN_V2                  8
#define FTS_TOUCH_DATA_LEN_V2               FRAME_MAX_SIZE
#define FTS_HI_RES_X_MAX                    16

#define FTS_FRAME_DATA_ADDR                 0x01

#ifdef TOUCH_DUMP_TIC_SUPPORT
#define FTS_DEBUG_DATA_ADDR                 0x3D
#endif /* TOUCH_DUMP_TIC_SUPPORT */

#define FTS_GESTURE_POINTS_MAX              6
#define FTS_GESTURE_DATA_LEN                (FTS_GESTURE_POINTS_MAX * 4 + 4)

#define FTS_SIZE_PEN                        15
#define FTS_SIZE_DEFAULT                    15

#define FTS_MAX_ID                          0x0A
#define FTS_TOUCH_OFF_E_XH                  0
#define FTS_TOUCH_OFF_XL                    1
#define FTS_TOUCH_OFF_ID_YH                 2
#define FTS_TOUCH_OFF_YL                    3
#define FTS_TOUCH_OFF_PRE                   4
#define FTS_TOUCH_OFF_AREA                  5
#define FTS_TOUCH_OFF_MINOR                 6
#define FTS_TOUCH_E_NUM                     1
#define FTS_X_MIN_DISPLAY_DEFAULT           0
#define FTS_Y_MIN_DISPLAY_DEFAULT           0
#define FTS_X_MAX_DISPLAY_DEFAULT           1200
#define FTS_Y_MAX_DISPLAY_DEFAULT           2608

#define FTS_TOUCH_DOWN                      0
#define FTS_TOUCH_UP                        1
#define FTS_TOUCH_CONTACT                   2
#define EVENT_DOWN(flag)                    ((flag == FTS_TOUCH_DOWN) || (flag == FTS_TOUCH_CONTACT))
#define EVENT_UP(flag)                      (flag == FTS_TOUCH_UP)

#define FTS_MAX_COMPATIBLE_TYPE             8
#define FTS_MAX_COMMMAND_LENGTH             16

#define FTS_MAX_TOUCH_BUF                   4096
#define FTS_MAX_BUS_BUF                     4096
#define FTS_RETVAL_IGNORE_TOUCHES           1
#define FTS_XIAOMI_TOUCHFEATURE
#define FTS_TOUCHSCREEN_FOD
#define FTS_FOD_BUF_LEN                     9
#define FTS_LOCKDOWN_INFO_SIZE              16
#define EXPERT_ARRAY_SIZE                   3
#define PANEL_ORIENTATION_DEGREE_0          0 /* normal portrait orientation */
#define PANEL_ORIENTATION_DEGREE_90         1 /* anticlockwise 90 degrees */
#define PANEL_ORIENTATION_DEGREE_180        2 /* anticlockwise 180 degrees */
#define PANEL_ORIENTATION_DEGREE_270        3 /* anticlockwise 270 degrees */

#ifdef FOCAL_SUPPORT_FOD_DEBUG
#define FTS_GES_READ_FOD_LEN                200
#endif

#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
#define FTS_GES_DEBUG_MODE01_LEN            220  /* MODE0/MODE1读取长度 */
#define FTS_GES_DEBUG_MODE2_LEN             50   /* MODE2读取长度 */
#define FTS_GES_DEBUG_MODE3_LEN             2056 /* MODE3读取长度 */
#define FTS_GES_DEBUG_DEFAULT_INTERVAL_MS   50   /* MODE2默认定时间隔 */
#define FTS_GES_DEBUG_VOLKEY_TIMEOUT_MS     500  /* MODE3音量键相邻按键最大间隔 */
#define FTS_GES_DEBUG_VOLKEY_SEQ_LEN        4    /* 音量键序列长度 */
#define FTS_GES_DEBUG_SWITCH_DELAY_MS       50   /* MODE3切换模式延时 */
#endif

#define FTS_MAX_STR_LABLE_LEN               40

#define FOCAL_DRIVER_VERSION                "FT3685G:2026.05.18-001"
#define MAX_DATA_LEN                        256

/*
 * Big-Endian/Little-Endian
 */
#define SOC_LITTLE_ENDIAN                   1
#define FTS_HTC_FRAMEDATA_SWAP
#define TOUCH_ENABLE_RAW_CRC
#define FOCALTECH_XM_HTC
#define FOCALTECH_THP_PRAME_SIZE            4096
#define CRC32_POLYNOMIAL                    0xE89061DB
#define BIG_SMALL_CHANGE
/* #define TOUCH_ID 0 */
#define TOUCH_ID                            (0)
/* for global */

#define VALUE_TYPE_SIZE 6
#define FTS_MAX_INI_VER_INFO                128

extern struct fts_test *fts_ftest;
extern hardware_operation_t hardware_operation;
extern hardware_param_t hardware_param;
extern int touch_mode[Touch_Mode_NUM][VALUE_TYPE_SIZE];
/*****************************************************************************
 *  Alternative mode (When something goes wrong, the modules may be able to solve the problem.)
 *****************************************************************************/
/*
 * For commnication error in PM(deep sleep) state
 */
#define FTS_PATCH_COMERR_PM                 1
#define FTS_TIMEOUT_COMERR_PM               850
/*****************************************************************************
 * Private enumerations, structures and unions using typedef
 *****************************************************************************/
struct ftxxxx_proc {
    struct proc_dir_entry *proc_entry;
    u8 opmode;
    u8 cmd_len;
    u8 cmd[FTS_MAX_COMMMAND_LENGTH];
};

struct fts_ts_platform_data {
    u32 irq_gpio;
    u32 irq_gpio_flags;
    u32 reset_gpio;
    u32 reset_gpio_flags;
    int avdd_gpio;
    int iovdd_gpio;
    char avdd_name[FTS_MAX_STR_LABLE_LEN];
    char iovdd_name[FTS_MAX_STR_LABLE_LEN];
    bool have_key;
    u32 key_number;
    u32 keys[FTS_MAX_KEYS];
    u32 key_y_coords[FTS_MAX_KEYS];
    u32 key_x_coords[FTS_MAX_KEYS];
    u32 x_max;
    u32 y_max;
    u32 x_min;
    u32 y_min;
    u32 max_touch_number;
    u32 super_resolution_factors;
    /* #ifdef CONFIG_TOUCHSCREEN_XIAOMI_TOUCHFEATURE */
    u32 touch_range_array[5];
    u32 touch_def_array[4];
    u32 touch_expert_array[4 * EXPERT_ARRAY_SIZE];
    /* #endif */
};

#ifdef TOUCH_THP_SUPPORT

#pragma pack(1)

#ifdef TOUCH_DUMP_TIC_SUPPORT
struct ST_RepotDbgBufThp {
    uint16_t frame_no;
    uint16_t frame_data[RAW_MAX_SIZE];
};
#endif /* TOUCH_DUMP_TIC_SUPPORT */

struct tp_frame {
    s64 time_ns;
    u64 frame_cnt;
    int fod_pressed;
    int fod_trackingId;
    char thp_frame_buf[PAGE_SIZE];
#ifdef TOUCH_DUMP_TIC_SUPPORT
    int dump_type;
    char thp_dbg_buf[sizeof(struct ST_RepotDbgBufThp)];
#endif /* TOUCH_DUMP_TIC_SUPPORT */
};

struct frame_afe_data {
    uint8_t protocol_type;
    uint8_t protocol_version;
    uint16_t head_cnt;
    int32_t crc;
    int32_t crc_len;
    int32_t n_crc;
    int32_t n_crc_len;
    uint8_t scan_saturation_state;
    uint8_t data_type;
    uint8_t event_info;
    uint8_t noise_lvl;
    uint8_t scan_mode;
    uint8_t scan_rate;
    uint16_t scan_freq;
    uint16_t frame_no;
    uint16_t drop_frame_no;
    uint16_t noise_r0;
    uint16_t noise_r1;
    uint16_t noise_r2;
    uint16_t noise_r3;
    uint16_t noise_r4;
    uint16_t noise_r5;
    uint16_t cur_frame_len;
    uint16_t next_frame_len;
    uint8_t numCol;
    uint8_t numRow;
    uint16_t ic_ms_time;
    uint16_t reserved_scan_rate;
    uint8_t reserved_scan_freq;
    uint8_t write_cmd_cnt;
    uint8_t frame_data_type;
    uint8_t flg_buf_high;
    uint8_t flg_buf_low;
    uint8_t debug_buf_size;
    uint16_t reserved_big_buf_size;
    uint16_t write_cmd;
    uint16_t mc_data[(ROW_NUM_CURRENT_POS + 2) * COL_NUM_CURRENT_POS];
    uint16_t scap_raw[ROW_NUM_CURRENT_POS + COL_NUM_CURRENT_POS + 2];
    uint16_t scap2_raw[ROW_NUM_CURRENT_POS + COL_NUM_CURRENT_POS + 2];
    uint16_t reserved_data[RESERVES_TOUCH_DATA_SIZE];
    uint8_t debug_buf[DEBUG_BUF_SIZE];
    uint8_t reserved_big_buf[RESERVES_BIG_BUF_SIZE];
};

struct frame_thp_data {
    uint8_t protocol_type;
    uint8_t protocol_version;
    uint16_t head_cnt;
    int32_t crc;
    int32_t crc_len;
    int32_t n_crc;
    int32_t n_crc_len;
    uint8_t scan_saturation_state;
    uint8_t data_type;
    uint8_t event_info;
    uint8_t noise_lvl;
    uint8_t scan_mode;
    uint8_t scan_rate;
    uint16_t scan_freq;
    uint16_t frame_no;
    uint16_t drop_frame_no;
    uint16_t noise_r0;
    uint16_t noise_r1;
    uint16_t noise_r2;
    uint16_t noise_r3;
    uint16_t noise_r4;
    uint16_t noise_r5;
    uint16_t cur_frame_len;
    uint16_t next_frame_len;
    uint8_t numCol;
    uint8_t numRow;
    uint16_t ic_ms_time;
    uint16_t reserved_scan_rate;
    uint8_t reserved_scan_freq;
    uint8_t write_cmd_cnt;
    uint8_t frame_data_type;
    uint8_t flg_buf_low;
    uint8_t flg_buf_high;
    uint8_t debug_buf_size;
    uint16_t reserved_big_buf_size;
    uint16_t write_cmd;
    uint16_t mc_data[TX_NUM *RX_NUM];
    uint16_t scap_raw[TX_NUM + RX_NUM];
    uint16_t scap2_raw[TX_NUM + RX_NUM];
    uint8_t debug_buf[DEBUG_BUF_SIZE];
    uint8_t reserved_big_buf[RESERVES_BIG_BUF_SIZE];
};
#pragma pack()

#endif

struct ts_event {
    int x;      /* x coordinate */
    int y;      /* y coordinate */
    int p;      /* pressure */
    int flag;   /* touch event flag: 0 -- down; 1-- up; 2 -- contact */
    int id;     /* touch ID */
    int area;
    int minor;
};

struct pen_event {
    int down;
    int inrange;
    int tip;
    int x;      /* x coordinate */
    int y;      /* y coordinate */
    int p;      /* pressure */
    int flag;   /* touch event flag: 0 -- down; 1-- up; 2 -- contact */
    int id;     /* touch ID */
    int tilt_x;
    int tilt_y;
    int azimuth;
    int tool_type;
};

struct fts_ts_data {
    struct i2c_client *client;
    struct spi_device *spi;
    u32 spi_speed;
    struct device *dev;
    struct input_dev *input_dev;
    struct class *fts_tp_class;
    struct device *fts_touch_dev;
    struct input_dev *pen_dev;
    struct fts_ts_platform_data *pdata;
    struct ts_ic_info ic_info;
    struct workqueue_struct *ts_workqueue;
    struct work_struct fwupg_work;
    struct delayed_work esdcheck_work;
    struct delayed_work prc_work;
    struct delayed_work fwdbg_work;
    /* power supply options */
    int charger_status;
    /* power supply options end */
    wait_queue_head_t ts_waitqueue;
    struct ftxxxx_proc proc;
    struct ftxxxx_proc proc_ta;
    spinlock_t irq_lock;
    struct mutex report_mutex;
    struct mutex bus_lock;
    struct pm_qos_request pm_qos_req_irq;
    unsigned long intr_jiffies;
    int irq;
    int log_level;
    int fw_is_running; /* confirm fw is running when using spi:default 0 */
    int dummy_byte;
#if defined(CONFIG_PM) && FTS_PATCH_COMERR_PM
    struct completion pm_completion;
    bool pm_suspend;
#endif
    bool suspended;
    bool need_work_in_suspend;
    bool fw_loading;
    bool irq_disabled;
    bool irq_wake;
    bool power_disabled;
    bool glove_mode;
    bool cover_mode;
    bool charger_mode;
    bool touch_analysis_support;
    bool prc_support;
    bool prc_mode;
    bool esd_support;
    bool fod_mode;
    u8 rst_pin_mode;/*0:default, 1: rst pin ok, 2:rst pin open */


    bool fwdbg_support;
    bool gesture_support; /* gesture enable or disable, default: disable */
    u8 gesture_bmode; /*gesture buffer mode*/

    int fod_fp_down;
    int fwdbg_value;

    u8 old_point_id;
    u8 pen_etype;
    struct pen_event pevent;
    struct ts_event events[FTS_MAX_POINTS_SUPPORT]; /* multi-touch */
    u8 touch_addr;
    u32 touch_size;
    u8 touch_fod_addr;
    u32 touch_fod_size;
    u8 *touch_buf;
    int touch_event_num;
    int touch_points;
    int key_state;
    int ta_flag;
    u32 ta_size;
    u8 *ta_buf;

    struct frame_thp_data frame_data;
    u8 *bus_tx_buf;
    u8 *bus_rx_buf;
    int bus_type;
    int bus_ver;
    struct regulator *iovdd;
    struct regulator *avdd;
    u8 lockdown_info[FTS_LOCKDOWN_INFO_SIZE];
#if FTS_PINCTRL_EN
    struct pinctrl *pinctrl;
    struct pinctrl_state *pins_active;
    struct pinctrl_state *pins_suspend;
    struct pinctrl_state *pins_release;
    struct pinctrl_state *pinctrl_state_spimode;
    struct pinctrl_state *pinctrl_dvdd_enable;
    struct pinctrl_state *pinctrl_dvdd_disable;
    struct pinctrl_state *pinctrl_cs_gpio_mode;
    struct pinctrl_state *pinctrl_cs_spi_mode;
#endif
#ifdef FTS_TOUCHSCREEN_FOD
    bool finger_in_fod;
    bool fod_finger_skip;
    int overlap_area;
    struct mutex fod_mutex;
    bool point_id_changed;
#endif

#if defined(CONFIG_FB) || defined(CONFIG_DRM)
    struct notifier_block fb_notif;
#elif defined(CONFIG_HAS_EARLYSUSPEND)
    struct early_suspend early_suspend;
#endif
    struct mutex cmd_update_mutex;
    int palm_sensor_switch;
    bool poweroff_on_sleep;
    u8 gesture_status;
    struct dentry *tpdbg_dentry;
    bool gamemode_enabled;
    bool power_status;
    bool is_expert_mode;
    u8 gesture_cmd;
    bool gesture_cmd_delay;
    int current_fps;
    int report_rate_status;
    int idle_rate_status;
    int fingerprint_authstate;
    void *notifier_cookie;
    struct delayed_work panel_notifier_register_work;
    bool enable_touch_raw;
    bool fod_pressed;
#ifdef TOUCH_THP_SUPPORT
    struct delayed_work thp_signal_work;
#ifdef TOUCH_DUMP_TIC_SUPPORT
    int dump_type;
    bool force_tic_dump;
#endif /* TOUCH_DUMP_TIC_SUPPORT */
#endif

#ifdef CONFIG_FACTORY_BUILD
    bool test_state;
    bool fac_dt2w_testing;
#endif
    char ini_ver[FTS_MAX_INI_VER_INFO];
    u8 debug_mode;
#ifdef FOCAL_GESTURE_DEBUG_SUPPORT
    struct delayed_work gesture_debug_work;
    u32 gesture_debug_interval_ms;
    bool gesture_debug_thread_running;
    struct mutex debug_mutex;
    struct input_handler volkey_handler;
    bool volkey_handler_registered;
    int volkey_seq_idx;
    unsigned long volkey_last_jiffies;
    struct work_struct volkey_work;
    u8 volkey_target_mode;
#endif
};

enum _FTS_GESTURE_DEBUG_MODE {
    DEBUG_MODE0 = 0x01,
    DEBUG_MODE1 = 0x02,
    DEBUG_MODE2 = 0x04,
    DEBUG_MODE3 = 0x08,
};

enum GESTURE_MODE_TYPE {
    GESTURE_DOUBLETAP,
    GESTURE_AOD,
    GESTURE_FOD,
};

enum THP_IC_MODE_COMD_TYPE {
    //2 byte，THP Only
    SET_IDLE_THD_TYPE                       = 0x10,
    SET_IDLE_RATE_TYPE                      = 0x11,
    SET_REPORT_RATE_TYPE                    = 0x13,
    SET_SCAN_FREQ_TYPE                      = 0x14,
    SET_SCAN_FREQ_HOPPING_EN_TYPE           = 0x15,
    SET_AFE_EN_TYPE                         = 0x16,
    SET_MC_SCAN_EN_TYPE                     = 0x17,
    SET_SC_SCAN_EN_TYPE                     = 0x18,
    SET_MC_CALIBRATION_EN_TYPE              = 0x19,
    SET_SC_CALIBRATION_EN_TYPE              = 0x1a,
    SET_INT_STATE_TYPE                      = 0x1b,
    SET_BASE_REFRESH_EN_TYPE                = 0x1c,
    SET_FRAME_DATA_TYPE_TYPE                = 0x1d,
    SET_CHLICK_GESTURE_EN_TYPE              = 0x21,
    SET_DOUBLE_CHLICK_EN_TYPE               = 0x22,
    SET_FLAG_BUF_TYPE                       = 0x23,
    SET_IC_LOG_LEVEL_TYPE                   = 0x24,
    SET_IC_CALIBRATEION_TYPE                = 0x25,
    SET_IC_SELF_TEST_TYPE                   = 0x26,
    SET_IC_SOFT_RETEST_TYPE                 = 0x27,
    SET_SCAN_SLOPE_TYPE                     = 0x28,
    SET_SCAN_VOLTAGE_TYPE                   = 0x29,
    SET_SCAN_NUM_TYPE                       = 0x2a,
    SET_SCAN_FREQ_NUM_TYPE                  = 0x2b,
    SET_FILTER_LEVEL_TYPE                   = 0x2d,
    SET_RAW_TYPE_TYPE                       = 0x2e,
    SET_IC_RUN_STEP_TYPE                    = 0x2F,
    SET_CRC_EN_TYPE                         = 0x30,
    SET_OPEN_TRANSPORT_MODE_TYPE            = 0x31, //set_spi_data
    SET_POS_GESTURE_EN_TYPE                 = 0x32,
    SET_IDLE_BASE_TYPE                      = 0x33,
    SET_IDLE_HIGH_BASE_EN_TYPE              = 0x35,
    SET_IDLE_HIGH_BASE_T_TYPE               = 0x36,
    SET_IDLE_HIGH_BASE_KEEP_TIME_TYPE       = 0x37,
    SET_IDLE_PERCENTAGE_THD_TYPE            = 0x38,
    SET_TOUCH_IC_INFO_TYPE                  = 0x3b,
    SET_LINE_SHIRT_EN_TYPE                  = 0xFF,
    SET_ACTIVE_STYLUS_PROTOCOL_TYPE         = 0xFF,
    ACTIVE_STYLUS_EN_TYPE                   = 0xFF,
    ACTIVE_STYLUS_ONLY_EN_TYPE              = 0xFF,
    ACTIVE_STYLUS_TOUCH_SIMULTANEOUSLY_TYPE = 0xFF,
    ACTIVE_STYLUS_SYNC_SUCESS_TYPE          = 0xFF,
    ACTIVE_STYLUS_GESTURE_MODE_TYPE         = 0xFF,
    SET_NULL_MODE_TYPE                      = 0xFF,
    SET_ENTER_SLEEP_MODE_TYPE               = 0xFF,
    SET_VSYNC_EN_TYPE                       = 0xFF,
    SET_HSYNC_EN_TYPE                       = 0xFF,
    SET_MC_RAW_MAX_TYPE                     = 0xFF,
    SET_SC_RAW_MAX_TYPE                     = 0xFF,
    SET_PEN_RAW_MAX_TYPE                    = 0xFF,
    //1 byte, THP & TIC
    SET_CHARGING_STATUS_EN_TYPE             = 0x8B,
    SET_EMPTY_INT_EN_TYPE                   = 0x94,
    SET_TEMPERATURE_STATUS_EN_TYPE          = 0x97,
    SET_IC_GESTRUE_FEEDBACK                 = 0x98,
    SET_GAME_MODE_EN_TYPE                   = 0x99,
    SET_IC_DOUBLE_SCAN                  = 0x9D,
    SET_THP_MODE_EN_TYPE                    = 0x9E,
    SET_IC_WORK_MODE_TYPE                   = 0xA5,
    SET_ID_G_HOST_RST_FLAG                  = 0xB6,
    SET_GLOVE_EN_TYPE                       = 0xC0,
    SET_FOD_EN_TYPE                         = 0xCF,
    SET_GESTURE_EN_TYPE                     = 0xD0,
    SET_DOUBLE_AND_SINGLE_CLICK_EN_TYPE     = 0xD1,
    //4 byte
    SET_DOWN_UP_THD_TYPE                    = 0x95,
};

enum _FTS_RAW_EN_TYPE {
    TYPE_TIC = 0x00,
    TYPE_THP = 0x41,
};

enum THP_WORK_MODE_TYPE {
    WORK_ACTIVE_MODE = 0,
    WORK_IDLE_MODE = 1,
    WORK_SLEEP_MODE = 3,
};

enum _FTS_BUS_TYPE {
    BUS_TYPE_NONE,
    BUS_TYPE_I2C,
    BUS_TYPE_SPI,
    BUS_TYPE_SPI_V2,
};

enum _FTS_BUS_VER {
    BUS_VER_DEFAULT = 1,
    BUS_VER_V2,
    BUS_VER_V3,
};

enum _FTS_TOUCH_ETYPE {
    TOUCH_DEFAULT = 0x00,
    TOUCH_PROTOCOL_v2 = 0x02,
    TOUCH_EXTRA_MSG = 0x08,
    TOUCH_PEN = 0x0B,
    TOUCH_GESTURE = 0x80,
    TOUCH_FW_INIT = 0x81,
    TOUCH_IGNORE = 0xFE,
    TOUCH_ERROR = 0xFF,
};

enum _FTS_STYLUS_ETYPE {
    STYLUS_DEFAULT,
    STYLUS_HOVER,
};

enum _FTS_GESTURE_BMODE {
    GESTURE_BM_REG,
    GESTURE_BM_TOUCH,
};

enum _FTS_FW_MODE {
    FW_MODE_NORMAL = 0xAA,
    FW_MODE_FACTORY = 0x55,
    FW_MODE_GESTURE = 0x66,
};

enum _FTS_RST_PIN_ETYPE {
    RST_PIN_DEFAULT = 0x00,
    RST_PIN_OK,
    RST_PIN_OPEN
};

MODULE_IMPORT_NS(VFS_internal_I_am_really_a_filesystem_and_am_NOT_a_driver);

/*****************************************************************************
 * Global variable or extern global variabls/functions
 *****************************************************************************/
extern struct fts_ts_data *fts_data;

/* communication interface */
int fts_read(u8 *cmd, u32 cmdlen, u8 *data, u32 datalen);
int fts_read_reg(u8 addr, u8 *value);
int fts_write(u8 *writebuf, u32 writelen);
int fts_write_reg(u8 addr, u8 value);
void fts_hid2std(void);
int fts_write_command(u8 cmd);
int fts_bus_configure(struct fts_ts_data *ts_data, u8 *buf, u32 size);
int fts_bus_transfer_direct(u8 *writebuf, u32 writelen, u8 *readbuf, u32 readlen);
int fts_reset_proc_for_test(int hdelayms);
int fts_spi_transfer_direct(u8 *writebuf, u32 writelen, u8 *readbuf, u32 readlen);
void fts_thp_signal_work(struct work_struct *work);
int fts_ts_probe_entry(struct fts_ts_data *ts_data);
int fts_ts_remove_entry(struct fts_ts_data *ts_data);
int fts_enable_touch_raw(int en);
int fts_get_x_resolution(void);
int fts_get_y_resolution(void);
int fts_get_rx_num(void);
int fts_get_tx_num(void);
int fts_get_super_resolution_factor(struct fts_ts_data *ts_data);
int fts_ic_self_test(char *type, int *result);
int fts_resume_suspend(bool resume, u8 gesture_type);
/* int fts_resume_suspend(bool resume, u8 gesture_type); */
int fts_get_system_info(char *buf);
int fts_get_ito_raw(char *data_dump_buf);
int fts_get_mutual_raw(char *data_dump_buf);
int fts_get_mutual_raw_lp(char *data_dump_buf);
int fts_ic_data_collect(char *buf, int *length);
int fts_get_ss_raw(char *data_dump_buf);
int fts_get_ss_raw_lp(char *data_dump_buf);
int fts_get_mutual_cx_lp(char *data_dump_buf);
int fts_get_ss_ix(char *data_dump_buf);
void fts_init_xiaomi_touchfeature_v3(struct fts_ts_data *ts_data);
int fts_htc_ic_getModeValue(common_data_t *common_data);
int fts_htc_ic_setModeValue(common_data_t *common_data);
int fts_thp_ic_write_interfaces(u8 addr, s32 *value, int value_len);

/* Gesture functions */
int fts_gesture_init(struct fts_ts_data *ts_data);
int fts_gesture_exit(struct fts_ts_data *ts_data);
void fts_gesture_recovery(struct fts_ts_data *ts_data);
int fts_gesture_readdata(struct fts_ts_data *ts_data, u8 *data);
int fts_gesture_suspend(struct fts_ts_data *ts_data);
int fts_gesture_resume(struct fts_ts_data *ts_data);
int fts_gesture_reg_write(u8 mask, bool enable);
#ifdef FTS_TOUCHSCREEN_FOD
int fts_fod_reg_write(u8 mask, bool enable);
int fts_read_and_report_foddata(struct fts_ts_data *data);
#endif
int set_screen_off_gestrue_failure_debug_mode(struct fts_ts_data *ts_data, u8 debug_mode);
int get_screen_off_gestrue_failure_debug_info(struct fts_ts_data *ts_data,
        u8 *data, size_t data_len);

#if FTS_FOD_EN
void fts_fod_enable(int enable);
#endif

/* Apk and functions */
void fts_remove_proc(struct fts_ts_data *ts_data);
int fts_create_apk_debug_channel(struct fts_ts_data *ts_data);
void fts_release_apk_debug_channel(struct fts_ts_data *ts_data);

/* ADB functions */
int fts_create_sysfs(struct fts_ts_data *ts_data);
int fts_remove_sysfs(struct fts_ts_data *ts_data);

/* ESD */
int fts_esdcheck_init(struct fts_ts_data *ts_data);
int fts_esdcheck_exit(struct fts_ts_data *ts_data);
void fts_esdcheck_switch(struct fts_ts_data *ts_data, bool enable);
void fts_esdcheck_proc_busy(struct fts_ts_data *ts_data, bool proc_debug);
void fts_esdcheck_suspend(struct fts_ts_data *ts_data);
void fts_esdcheck_resume(struct fts_ts_data *ts_data);
bool fts_esdcheck_is_running(struct fts_ts_data *ts_data);

/* Host test */
#if FTS_TEST_EN
int fts_test_init(struct fts_ts_data *ts_data);
int fts_test_exit(struct fts_ts_data *ts_data);
#endif

/* Point Report Check*/
int fts_point_report_check_init(struct fts_ts_data *ts_data);
int fts_point_report_check_exit(struct fts_ts_data *ts_data);
void fts_prc_queue_work(struct fts_ts_data *ts_data);

/* FW upgrade */
int fts_fwupg_init(struct fts_ts_data *ts_data);
int fts_fwupg_exit(struct fts_ts_data *ts_data);
int fts_upgrade_bin(char *fw_name, bool force);
int fts_enter_test_environment(bool test_state);
int fts_flash_read(u32 addr, u8 *buf, u32 len);
int fts_enter_normal_fw(void);
int fts_fw_recovery(void);

/* Other */
void fts_msleep(unsigned long msecs);
int fts_reset_proc(int hdelayms);
int fts_recover_after_reset(void);
int fts_check_cid(struct fts_ts_data *ts_data, u8 id_h);
int fts_wait_tp_to_valid(void);
void fts_release_all_finger(void);
void fts_tp_state_recovery(struct fts_ts_data *ts_data);
int fts_ex_mode_init(struct fts_ts_data *ts_data);
int fts_ex_mode_exit(struct fts_ts_data *ts_data);
int fts_ex_mode_recovery(struct fts_ts_data *ts_data);

void fts_irq_disable(void);
void fts_irq_enable(void);

int fts_fwdbg_init(struct fts_ts_data *ts_data);
int fts_fwdbg_exit(struct fts_ts_data *ts_data);
int fts_fwdbg_readdata(struct fts_ts_data *ts_data, u8 *buf);
void fts_fwdbg_handle_reset(struct fts_ts_data *ts_data);

int fts_get_lockdown_information(struct fts_ts_data *ts_data);

extern int mi_disp_set_fod_queue_work(u32 fod_btn, bool from_touch);

/* Functional encapsulation start */
int fts_charger_on(struct fts_ts_data *ts_data, int charger_state);
int fts_palm_on(struct fts_ts_data *ts_data, bool on);
/* Functional encapsulation end */


/* add by xiaomi */
extern int pinctrl_select_state(struct pinctrl *p, struct pinctrl_state *s);
extern struct pinctrl *__must_check devm_pinctrl_get(struct device *dev);
extern struct pinctrl_state *__must_check pinctrl_lookup_state(struct pinctrl *p, const char *name);
extern void devm_pinctrl_put(struct pinctrl *p);
/* end add by xiaomi */

#endif /* __LINUX_FOCALTECH_CORE_H__ */
