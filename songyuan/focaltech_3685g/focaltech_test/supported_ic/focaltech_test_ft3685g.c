/************************************************************************
* Copyright (c) 2012-2021, Focaltech Systems (R), All Rights Reserved.
*
* File Name: Focaltech_test_ft5883.c
*
* Author: Focaltech Driver Team
*
* Created: 2021-08-16
*
* Abstract:
*
************************************************************************/

/*****************************************************************************
* included header files
*****************************************************************************/
#include "../focaltech_test.h"

/*****************************************************************************
* private constant and macro definitions using #define
*****************************************************************************/
#define MAX_RAW_CNT                     5

/*****************************************************************************
* Static function
*****************************************************************************/

static int short_test_ch_to_all(
    struct fts_test *tdata, int *res, int *res_offset, u8 *ab_ch, bool *result)
{
    int ret = 0;
    int i = 0;
    int min_cc = tdata->ic.mc_sc.thr.basic.short_cc;
    int ch_num = tdata->sc_node.tx_num + tdata->sc_node.rx_num + 1;
    int byte_num = ch_num * 2;
    u8 ab_ch_num = 0;
    int temp = 0;
    bool is_ch_pass = true;
    struct item_error_result *error_result = &tdata->short_error_result;

    FTS_TEST_DBG("short test:channel to all other\n");
    /*get resistance data*/
    ret = short_get_adc_data_mc(TEST_RETVAL_AA, byte_num, &res_offset[0], \
                                FACTROY_REG_SHORT2_OFFSET);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("get weak short offset data fail,ret:%d\n", ret);
        return ret;
    }

    ret = short_get_adc_data_mc(TEST_RETVAL_AA, byte_num, &res[0], \
                                FACTROY_REG_SHORT2_CA);
    error_result->error_data_cnt = 0;
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("get weak short data fail,ret:%d\n", ret);
        return ret;
    }

    *result = true;
    for (i = 0; i < ch_num; i++) {
        temp = res[i];
        is_ch_pass = true;
        if (res[i] - res_offset[i] > 3133) {
            ab_ch_num++;
            ab_ch[ab_ch_num] = i;
            *result = false;
            is_ch_pass = false;
        } else if (res[i] - res_offset[i] != 2633) {
            res[i] = fts_abs((res[i] - res_offset[i]) * 200 / (2633 - (res[i] - res_offset[i])));
            if (res[i] < min_cc) {
                ab_ch_num++;
                ab_ch[ab_ch_num] = i;
                *result = false;
                is_ch_pass = false;
            }
        } else {
            res[i] = 99999;
        }

        if (!is_ch_pass) {
            error_result->error_data[error_result->error_data_cnt].col = i;
            error_result->error_data[error_result->error_data_cnt].row = i;
            error_result->error_data[error_result->error_data_cnt].cur = temp;
            error_result->error_data[error_result->error_data_cnt].min = min_cc;
            error_result->error_data_cnt++;
        }
    }

    if (ab_ch_num) {
        print_buffer(res, ch_num, ch_num);
        ab_ch[0] = ab_ch_num;
        pr_info("[FTS_TS]ab_ch:");
        for (i = 0; i < ab_ch_num + 1; i++) {
            pr_info("%2d ", ab_ch[i]);
        }
        pr_info("\n");
    }

    return 0;
}

static int get_rawdata_ft5883(struct fts_test *tdata, int *raw)
{
    int ret = 0;
    int i = 0;
    int j = 0;
    int *t_raw = NULL;

    if (!tdata || !raw) {
        FTS_TEST_SAVE_ERR("tdata/raw is null");
        return -EINVAL;
    }

    t_raw = fts_malloc(tdata->node.node_num * sizeof(int));
    if (!t_raw) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    memset(raw, 0, tdata->node.node_num * sizeof(int));
    for (i = 0; i < MAX_RAW_CNT; i++) {
        ret = get_rawdata(t_raw);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("get rawdata fail,ret=%d\n", ret);
            fts_free(t_raw);
            return ret;
        }

        for (j = 0; j < tdata->node.node_num; j++) {
            raw[j] += t_raw[j];
        }
    }

    for (j = 0; j < tdata->node.node_num; j++) {
        raw[j] /= MAX_RAW_CNT;
    }

    fts_free(t_raw);
    return 0;
}


static int get_cb_ft5883(int *cb_buf, int byte_num, bool is_cf)
{
    int ret = 0;
    int i = 0;
    u8 cb[SC_NUM_MAX] = { 0 };

    if (byte_num > SC_NUM_MAX) {
        FTS_TEST_SAVE_ERR("CB byte(%d)>max(%d)", byte_num, SC_NUM_MAX);
        return -EINVAL;
    }

    fts_test_write_reg(DEVIDE_MODE_ADDR, 0x40);
    sys_delay(10);

    ret = fts_test_write_reg(FACTORY_REG_MC_SC_CB_H_ADDR_OFF, 0);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("write cb_h addr offset fail\n");
        return ret;
    }


    ret = fts_test_write_reg(FACTORY_REG_MC_SC_CB_ADDR_OFF, 0);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("write cb addr offset fail\n");
        return ret;
    }

    ret = fts_test_read(FACTORY_REG_MC_SC_CB_ADDR, cb, byte_num);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("read cb fail\n");
        return ret;
    }

    for (i = 0; i < byte_num; i++) {
        if (is_cf)
            cb_buf[i] = (cb[i] & 0x80) ? -((cb[i] & 0x3F)) : (cb[i] & 0x3F);
        else
            cb_buf[i] = (cb[i] & 0x80) ? -((cb[i] & 0x7F)) : (cb[i] & 0x7F);
    }

    return 0;
}

static int ft5883_read_rawdata(
    struct fts_test *tdata,
    u8 off_addr,
    u8 off_val,
    u8 rawdata_addr,
    int byte_num,
    int *data)
{
    int ret = 0;

    /* set line addr or rawdata start addr */
    ret = fts_test_write_reg(off_addr, off_val);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("wirte line/start addr fail\n");
        return ret;
    }

    if (tdata->func->raw_u16)
        ret = read_mass_data_u16(rawdata_addr, byte_num, data);
    else
        ret = read_mass_data(rawdata_addr, byte_num, data);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("read rawdata fail\n");
        return ret;
    }

    return 0;
}

static int get_rawdata_mc_sc_ft5883(enum wp_type wp, int *data, int byte_num)
{
    int ret = 0;
    u8 val = 0;
    u8 addr = 0;
    u8 rawdata_addr = 0;
    struct fts_test *tdata = fts_ftest;

    if ((NULL == tdata) || (NULL == tdata->func)) {
        FTS_TEST_SAVE_ERR("test/func is null\n");
        return -EINVAL;
    }

    addr = FACTORY_REG_LINE_ADDR;
    rawdata_addr = FACTORY_REG_RAWDATA_ADDR_MC_SC;
    if (WATER_PROOF_ON == wp) {
        val = 0xAC;
    } else if (WATER_PROOF_OFF == wp) {
        val = 0xAB;
    } else if (HIGH_SENSITIVITY == wp) {
        val = 0xA0;
    } else if (HOV == wp) {
        val = 0xA1;
    } else if (NORMAL_DIFF == wp) {
        val = 0xA2;
    }

    ret = ft5883_read_rawdata(tdata, addr, val, rawdata_addr, byte_num, data);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("read rawdata fail\n");
        return ret;
    }

    return 0;
}

static int scap_cb_ccbypass(struct fts_test *tdata, int *scap_cb, bool *result)
{
    int ret = 0;
    int i = 0;
    u8 wc_sel = 0;
    u8 hc_sel = 0;
    u8 sdt_mode = 0;
    u8 hybrid_mode = 0;
    u8 normal_diff_mode = 0;
    u8 scap_gcb_tx = 0;
    u8 scap_gcb_rx = 0;
    int byte_num = tdata->sc_node.node_num;
    bool tmp_result = false;
    bool tmp2_result = false;
    bool tmp3_result = false;
    bool tmp4_result = false;
    bool tmp5_result = false;
    bool fw_wp_check = false;
    bool tx_check = false;
    bool rx_check = false;
    int *scb_tmp = NULL;
    int scb_cnt = 0;
    struct mc_sc_threshold *thr = &tdata->ic.mc_sc.thr;
    struct item_error_result *error_result = &tdata->cb_on_error_result;
    struct item_error_result *error2_result = &tdata->cb_off_error_result;
    struct item_error_result *error3_result = &tdata->cb_sdt_error_result;
    struct item_error_result *error4_result = &tdata->cb_hybrid_error_result;
    struct item_error_result *error5_result = &tdata->cb_normal_diff_error_result;
    int temp_byte_num = 0;

    FTS_TEST_FUNC_ENTER();
    if (!thr->scap_cb_on_min || !thr->scap_cb_on_max
        || !thr->scap_cb_off_min || !thr->scap_cb_off_max
        || !thr->scap_cb_sdt_min || !thr->scap_cb_sdt_max
        || !thr->scap_cb_hybrid_min || !thr->scap_cb_hybrid_max
        || !thr->scap_cb_normal_diff_min || !thr->scap_cb_normal_diff_max) {
        FTS_TEST_SAVE_ERR("scap_cb_on/off/sdt/hybrid/normal_diff_min/max is null\n");
        ret = -EINVAL;
        return ret;
    }

    /* get waterproof channel select */
    ret = fts_test_read_reg(FACTORY_REG_WC_SEL, &wc_sel);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("read water_channel_sel fail,ret=%d\n", ret);
        return ret;
    }

    ret = fts_test_read_reg(FACTORY_REG_HC_SEL, &hc_sel);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("read high_channel_sel fail,ret=%d\n", ret);
        return ret;
    }

    fts_ftest->result_cb_on_max = 0;
    fts_ftest->result_cb_on_min = 0xffff;
    fts_ftest->result_cb_off_max = 0;
    fts_ftest->result_cb_off_min = 0xffff;
    fts_ftest->result_cb_sdt_max = 0;
    fts_ftest->result_cb_sdt_min = 0xffff;
    fts_ftest->result_cb_hybrid_max = 0;
    fts_ftest->result_cb_hybrid_min = 0xffff;
    fts_ftest->result_cb_normal_diff_max = 0;
    fts_ftest->result_cb_normal_diff_min = 0xffff;

    /* water proof on check */
    tmp_result = true;
    fw_wp_check = get_fw_wp(wc_sel, WATER_PROOF_ON);
    if (thr->basic.scap_cb_wp_on_check && fw_wp_check) {
        tdata->csv_item_cnt += 2;
        tdata->csv_item_scb |= 0x01;
        scb_tmp = scap_cb + scb_cnt;
        /* 1:waterproof 0:non-waterproof */
        ret = fts_test_write_reg(FACTORY_REG_MC_SC_MODE, WATER_PROOF_ON);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set mc_sc mode fail\n");
            return ret;
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            return ret;
        }

        ret = get_cb_ft5883(scb_tmp, byte_num, false);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read sc_cb fail,ret=%d\n", ret);
            return ret;
        }

        ret = fts_test_read_reg(FACTROY_REG_SCAP_GCB_RX, &scap_gcb_rx);
        if (ret) {
            FTS_TEST_SAVE_ERR("read GCB_RX fail,ret=%d\n", ret);
            return ret;
        }

        ret = fts_test_read_reg(FACTROY_REG_SCAP_GCB_TX, &scap_gcb_tx);
        if (ret) {
            FTS_TEST_SAVE_ERR("read GCB_TX fail,ret=%d\n", ret);
            return ret;
        }
        scb_tmp[tdata->sc_node.node_num + tdata->sc_node.rx_num] = scap_gcb_rx;
        scb_tmp[tdata->sc_node.node_num + tdata->sc_node.rx_num * 2] = scap_gcb_tx;

        /* show Scap CB */
        FTS_TEST_SAVE_INFO("scap_cb in waterproof on mode:\n");
        show_data_mc_sc(scb_tmp);
        FTS_TEST_SAVE_INFO("GCB RX:%d,TX:%d\n", scap_gcb_rx, scap_gcb_tx);

        /* compare */
        tx_check = get_fw_wp(wc_sel, WATER_PROOF_ON_TX);
        rx_check = get_fw_wp(wc_sel, WATER_PROOF_ON_RX);
        error_result->error_data_cnt = 0;
        for (i = 0; i < tdata->sc_node.node_num; i++) {
            if (0 == tdata->node_valid_sc[i])
                continue;
            if ((rx_check && (i < tdata->sc_node.rx_num)) ||
                (tx_check && (i >= tdata->sc_node.rx_num))) {
                if (fts_ftest->result_cb_on_max < scb_tmp[i])
                    fts_ftest->result_cb_on_max = scb_tmp[i];

                if (fts_ftest->result_cb_on_min > scb_tmp[i])
                    fts_ftest->result_cb_on_min = scb_tmp[i];
                if ((scb_tmp[i] < thr->scap_cb_on_min[i]) ||
                    (scb_tmp[i] > thr->scap_cb_on_max[i])) {
                    FTS_TEST_SAVE_ERR("test fail,CH%d=%5d,range=(%5d,%5d)\n",
                                      i + 1, scb_tmp[i],
                                      thr->scap_cb_on_min[i],
                                      thr->scap_cb_on_max[i]);
                    error_result->error_data[error_result->error_data_cnt].col = i + 1;
                    error_result->error_data[error_result->error_data_cnt].cur = scb_tmp[i];
                    error_result->error_data[error_result->error_data_cnt].min = thr->scap_cb_on_min[i];
                    error_result->error_data[error_result->error_data_cnt].max = thr->scap_cb_on_max[i];
                    error_result->error_data_cnt++;
                    tmp_result = false;
                }
            }
        }

        if (rx_check && ((scap_gcb_rx < thr->basic.scap_cb_on_gcb_min) ||
                         (scap_gcb_rx > thr->basic.scap_cb_on_gcb_max))) {
            FTS_TEST_SAVE_ERR("test fail,gcb_rx:%5d,range=(%5d,%5d)\n",
                              scap_gcb_rx,
                              thr->basic.scap_cb_on_gcb_min,
                              thr->basic.scap_cb_on_gcb_max);
            tmp_result = false;
        }

        if (tx_check && ((scap_gcb_tx < thr->basic.scap_cb_on_gcb_min) ||
                         (scap_gcb_tx > thr->basic.scap_cb_on_gcb_max))) {
            FTS_TEST_SAVE_ERR("test fail,gcb_tx:%5d,range=(%5d,%5d)\n",
                              scap_gcb_tx,
                              thr->basic.scap_cb_on_gcb_min,
                              thr->basic.scap_cb_on_gcb_max);
            tmp_result = false;
        }

        scb_cnt += (tdata->sc_node.node_num + tdata->sc_node.rx_num) * 2;
    }

    /* water proof off check */
    tmp2_result = true;
    fw_wp_check = get_fw_wp(wc_sel, WATER_PROOF_OFF);
    if (thr->basic.scap_cb_wp_off_check && fw_wp_check) {
        tdata->csv_item_cnt += 2;
        tdata->csv_item_scb |= 0x02;
        scb_tmp = scap_cb + scb_cnt;
        /* 1:waterproof 0:non-waterproof */
        ret = fts_test_write_reg(FACTORY_REG_MC_SC_MODE, WATER_PROOF_OFF);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set mc_sc mode fail\n");
            return ret;
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            return ret;
        }
        fts_test_write_reg(0x00, 0x40);
        ret = get_cb_ft5883(scb_tmp, byte_num, false);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read sc_cb fail,ret=%d\n", ret);
            return ret;
        }

        ret = fts_test_read_reg(FACTROY_REG_SCAP_GCB_RX, &scap_gcb_rx);
        if (ret) {
            FTS_TEST_SAVE_ERR("read GCB_RX fail,ret=%d\n", ret);
            return ret;
        }

        ret = fts_test_read_reg(FACTROY_REG_SCAP_GCB_TX, &scap_gcb_tx);
        if (ret) {
            FTS_TEST_SAVE_ERR("read GCB_TX fail,ret=%d\n", ret);
            return ret;
        }
        scb_tmp[tdata->sc_node.node_num + tdata->sc_node.rx_num] = scap_gcb_rx;
        scb_tmp[tdata->sc_node.node_num + tdata->sc_node.rx_num * 2] = scap_gcb_tx;

        /* show Scap CB */
        FTS_TEST_SAVE_INFO("scap_cb in waterproof off mode:\n");
        show_data_mc_sc(scb_tmp);
        FTS_TEST_SAVE_INFO("GCB RX:%d,TX:%d\n", scap_gcb_rx, scap_gcb_tx);

        /* compare */
        tx_check = get_fw_wp(wc_sel, WATER_PROOF_OFF_TX);
        rx_check = get_fw_wp(wc_sel, WATER_PROOF_OFF_RX);
        error2_result->error_data_cnt = 0;
        for (i = 0; i < tdata->sc_node.node_num; i++) {
            if (0 == tdata->node_valid_sc[i])
                continue;
            if ((rx_check && (i < tdata->sc_node.rx_num)) || (tx_check && (i >= tdata->sc_node.rx_num))) {
                if (fts_ftest->result_cb_off_max < scb_tmp[i])
                    fts_ftest->result_cb_off_max = scb_tmp[i];

                if (fts_ftest->result_cb_off_min > scb_tmp[i])
                    fts_ftest->result_cb_off_min = scb_tmp[i];
                if ((scb_tmp[i] < thr->scap_cb_off_min[i]) || (scb_tmp[i] > thr->scap_cb_off_max[i])) {
                    FTS_TEST_SAVE_ERR("test fail,CH%d=%5d,range=(%5d,%5d)\n", i + 1, scb_tmp[i], thr->scap_cb_off_min[i],
                                      thr->scap_cb_off_max[i]);
                    error2_result->error_data[error2_result->error_data_cnt].col = i + 1;
                    error2_result->error_data[error2_result->error_data_cnt].cur = scb_tmp[i];
                    error2_result->error_data[error2_result->error_data_cnt].min = thr->scap_cb_off_min[i];
                    error2_result->error_data[error2_result->error_data_cnt].max = thr->scap_cb_off_max[i];
                    error2_result->error_data_cnt++;
                    tmp2_result = false;
                }
            }
        }

        if (rx_check && ((scap_gcb_rx < thr->basic.scap_cb_off_gcb_min) ||
                         (scap_gcb_rx > thr->basic.scap_cb_off_gcb_max))) {
            FTS_TEST_SAVE_ERR("test fail,gcb_rx:%5d,range=(%5d,%5d)\n",
                              scap_gcb_rx,
                              thr->basic.scap_cb_off_gcb_min,
                              thr->basic.scap_cb_off_gcb_max);
            tmp2_result = false;
        }

        if (tx_check && ((scap_gcb_tx < thr->basic.scap_cb_off_gcb_min) ||
                         (scap_gcb_tx > thr->basic.scap_cb_off_gcb_max))) {
            FTS_TEST_SAVE_ERR("test fail,gcb_tx:%5d,range=(%5d,%5d)\n",
                              scap_gcb_tx,
                              thr->basic.scap_cb_off_gcb_min,
                              thr->basic.scap_cb_off_gcb_max);
            tmp2_result = false;
        }

        scb_cnt += (tdata->sc_node.node_num + tdata->sc_node.rx_num) * 2;
    }

    /*sdt mode*/
    tmp3_result = true;
    sdt_mode = (hc_sel & 0x03);
    if ((thr->basic.scap_cb_sdt_check && sdt_mode) && (sdt_mode != 0x01)) {
        if (sdt_mode == 0x02) {
            temp_byte_num = tdata->sc_node.rx_num;
        } else {
            temp_byte_num = tdata->sc_node.rx_num * 2;
        }
        tdata->csv_item_cnt += 2;
        tdata->csv_item_scb |= 0x04;
        scb_tmp = scap_cb + scb_cnt;
        /* 1:waterproof 0:non-waterproof */
        ret = fts_test_write_reg(FACTORY_REG_MC_SC_MODE, HIGH_SENSITIVITY);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set mc_sc mode fail\n");
            return ret;
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            return ret;
        }

        ret = get_cb_ft5883(scb_tmp, temp_byte_num, false);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read sc_cb fail,ret=%d\n", ret);
            return ret;
        }

        ret = fts_test_read_reg(FACTROY_REG_SCAP_GCB_RX, &scap_gcb_rx);
        if (ret) {
            FTS_TEST_SAVE_ERR("read GCB_RX fail,ret=%d\n", ret);
            return ret;
        }

        ret = fts_test_read_reg(FACTROY_REG_SCAP_GCB_TX, &scap_gcb_tx);
        if (ret) {
            FTS_TEST_SAVE_ERR("read GCB_TX fail,ret=%d\n", ret);
            return ret;
        }
        scb_tmp[tdata->sc_node.node_num + tdata->sc_node.rx_num] = scap_gcb_rx;
        scb_tmp[tdata->sc_node.node_num + tdata->sc_node.rx_num * 2] = scap_gcb_tx;

        /* show Scap CB */
        FTS_TEST_SAVE_INFO("scap_cb in sdt mode:\n");
        print_buffer(scb_tmp, temp_byte_num, tdata->sc_node.rx_num);
        FTS_TEST_SAVE_INFO("GCB RX:%d,TX:%d\n", scap_gcb_rx, scap_gcb_tx);

        /* compare */
        tx_check = ((sdt_mode == 1) || (sdt_mode == 3));
        rx_check = ((sdt_mode == 2) || (sdt_mode == 3));
        error3_result->error_data_cnt = 0;
        for (i = 0; i < tdata->sc_node.node_num; i++) {
            if (0 == tdata->node_valid_sc[i])
                continue;

            if ((rx_check && (i < tdata->sc_node.rx_num)) ||
                (tx_check && (i >= tdata->sc_node.rx_num))) {

                if (fts_ftest->result_cb_sdt_max < scb_tmp[i])
                    fts_ftest->result_cb_sdt_max = scb_tmp[i];

                if (fts_ftest->result_cb_sdt_min > scb_tmp[i])
                    fts_ftest->result_cb_sdt_min = scb_tmp[i];

                if ((scb_tmp[i] < thr->scap_cb_sdt_min[i]) ||
                    (scb_tmp[i] > thr->scap_cb_sdt_max[i])) {
                    FTS_TEST_SAVE_ERR("test fail,CH%d=%5d,range=(%5d,%5d)\n",
                                      i + 1, scb_tmp[i],
                                      thr->scap_cb_sdt_min[i],
                                      thr->scap_cb_sdt_max[i]);
                    error3_result->error_data[error3_result->error_data_cnt].col = i + 1;
                    error3_result->error_data[error3_result->error_data_cnt].cur = scb_tmp[i];
                    error3_result->error_data[error3_result->error_data_cnt].min = thr->scap_cb_sdt_min[i];
                    error3_result->error_data[error3_result->error_data_cnt].max = thr->scap_cb_sdt_max[i];
                    error3_result->error_data_cnt++;
                    tmp3_result = false;
                }
            }
        }

        if (rx_check && ((scap_gcb_rx < thr->basic.scap_cb_sdt_gcb_min) ||
                         (scap_gcb_rx > thr->basic.scap_cb_sdt_gcb_max))) {
            FTS_TEST_SAVE_ERR("test fail,gcb_rx:%5d,range=(%5d,%5d)\n",
                              scap_gcb_rx,
                              thr->basic.scap_cb_sdt_gcb_min,
                              thr->basic.scap_cb_sdt_gcb_max);
            tmp3_result = false;
        }

        if (tx_check && ((scap_gcb_tx < thr->basic.scap_cb_sdt_gcb_min) ||
                         (scap_gcb_tx > thr->basic.scap_cb_sdt_gcb_max))) {
            FTS_TEST_SAVE_ERR("test fail,gcb_tx:%5d,range=(%5d,%5d)\n",
                              scap_gcb_tx,
                              thr->basic.scap_cb_sdt_gcb_min,
                              thr->basic.scap_cb_sdt_gcb_max);
            tmp3_result = false;
        }

        scb_cnt += (tdata->sc_node.node_num + tdata->sc_node.rx_num) * 2;
    } else if ((thr->basic.scap_cb_sdt_check && sdt_mode) && (sdt_mode == 0x01)) {
        FTS_TEST_SAVE_ERR("sdt mode is : 0x%x\n", sdt_mode);
        tmp3_result = false;
    }

    /*Hybrid mode*/
    tmp4_result = true;
    hybrid_mode = ((hc_sel >> 2) & 0x03);
    if (thr->basic.scap_cb_hybrid_check && hybrid_mode) {
        tdata->csv_item_cnt += 2;
        tdata->csv_item_scb |= 0x08;
        scb_tmp = scap_cb + scb_cnt;
        /* 1:waterproof 0:non-waterproof */
        ret = fts_test_write_reg(FACTORY_REG_MC_SC_MODE, HOV);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set mc_sc mode fail\n");
            return ret;
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            return ret;
        }

        ret = get_cb_ft5883(scb_tmp, byte_num, false);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read sc_cb fail,ret=%d\n", ret);
            return ret;
        }
        ret = fts_test_read_reg(FACTROY_REG_SCAP_GCB_RX, &scap_gcb_rx);
        if (ret) {
            FTS_TEST_SAVE_ERR("read GCB_RX fail,ret=%d\n", ret);
            return ret;
        }

        ret = fts_test_read_reg(FACTROY_REG_SCAP_GCB_TX, &scap_gcb_tx);
        if (ret) {
            FTS_TEST_SAVE_ERR("read GCB_TX fail,ret=%d\n", ret);
            return ret;
        }
        scb_tmp[tdata->sc_node.node_num + tdata->sc_node.rx_num] = scap_gcb_rx;
        scb_tmp[tdata->sc_node.node_num + tdata->sc_node.rx_num * 2] = scap_gcb_tx;
        /* show Scap CB */
        FTS_TEST_SAVE_INFO("scap_cb in hybrid mode:\n");
        show_data_mc_sc(scb_tmp);
        FTS_TEST_SAVE_INFO("GCB RX:%d,TX:%d\n", scap_gcb_rx, scap_gcb_tx);

        /* compare */
        tx_check = ((hybrid_mode == 1) || (hybrid_mode == 3));
        rx_check = ((hybrid_mode == 2) || (hybrid_mode == 3));
        error4_result->error_data_cnt = 0;
        for (i = 0; i < tdata->sc_node.node_num; i++) {
            if (0 == tdata->node_valid_sc[i])
                continue;

            if ((rx_check && (i < tdata->sc_node.rx_num)) ||
                (tx_check && (i >= tdata->sc_node.rx_num))) {

                if (fts_ftest->result_cb_hybrid_max < scb_tmp[i])
                    fts_ftest->result_cb_hybrid_max = scb_tmp[i];

                if (fts_ftest->result_cb_hybrid_min > scb_tmp[i])
                    fts_ftest->result_cb_hybrid_min = scb_tmp[i];

                if ((scb_tmp[i] < thr->scap_cb_hybrid_min[i]) ||
                    (scb_tmp[i] > thr->scap_cb_hybrid_max[i])) {
                    FTS_TEST_SAVE_ERR("test fail,CH%d=%5d,range=(%5d,%5d)\n",
                                      i + 1, scb_tmp[i],
                                      thr->scap_cb_hybrid_min[i],
                                      thr->scap_cb_hybrid_max[i]);
                    error4_result->error_data[error4_result->error_data_cnt].col = i + 1;
                    error4_result->error_data[error4_result->error_data_cnt].cur = scb_tmp[i];
                    error4_result->error_data[error4_result->error_data_cnt].min = thr->scap_cb_hybrid_min[i];
                    error4_result->error_data[error4_result->error_data_cnt].max = thr->scap_cb_hybrid_max[i];
                    error4_result->error_data_cnt++;
                    tmp4_result = false;
                }
            }
        }

        if (rx_check && ((scap_gcb_rx < thr->basic.scap_cb_hybrid_gcb_min) ||
                         (scap_gcb_rx > thr->basic.scap_cb_hybrid_gcb_max))) {
            FTS_TEST_SAVE_ERR("test fail,gcb_rx:%5d,range=(%5d,%5d)\n",
                              scap_gcb_rx,
                              thr->basic.scap_cb_hybrid_gcb_min,
                              thr->basic.scap_cb_hybrid_gcb_max);
            tmp4_result = false;
        }

        if (tx_check && ((scap_gcb_tx < thr->basic.scap_cb_hybrid_gcb_min) ||
                         (scap_gcb_tx > thr->basic.scap_cb_hybrid_gcb_max))) {
            FTS_TEST_SAVE_ERR("test fail,gcb_tx:%5d,range=(%5d,%5d)\n",
                              scap_gcb_tx,
                              thr->basic.scap_cb_hybrid_gcb_min,
                              thr->basic.scap_cb_hybrid_gcb_max);
            tmp4_result = false;
        }
        scb_cnt += (tdata->sc_node.node_num + tdata->sc_node.rx_num) * 2;
    }

    /*normal diff mode*/
    tmp5_result = true;
    normal_diff_mode = ((hc_sel >> 4) & 0x03);
    if (thr->basic.scap_cb_normal_diff_check && normal_diff_mode) {
        tdata->csv_item_cnt += 2;
        tdata->csv_item_scb |= 0x10;
        scb_tmp = scap_cb + scb_cnt;
        /* 1:waterproof 0:non-waterproof */
        ret = fts_test_write_reg(FACTORY_REG_MC_SC_MODE, NORMAL_DIFF);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set mc_sc mode fail\n");
            return ret;
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            return ret;
        }

        ret = get_cb_ft5883(scb_tmp, byte_num, false);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read sc_cb fail,ret=%d\n", ret);
            return ret;
        }
        ret = fts_test_read_reg(FACTROY_REG_SCAP_GCB_RX, &scap_gcb_rx);
        if (ret) {
            FTS_TEST_SAVE_ERR("read GCB_RX fail,ret=%d\n", ret);
            return ret;
        }

        ret = fts_test_read_reg(FACTROY_REG_SCAP_GCB_TX, &scap_gcb_tx);
        if (ret) {
            FTS_TEST_SAVE_ERR("read GCB_TX fail,ret=%d\n", ret);
            return ret;
        }
        scb_tmp[tdata->sc_node.node_num + tdata->sc_node.rx_num] = scap_gcb_rx;
        scb_tmp[tdata->sc_node.node_num + tdata->sc_node.rx_num * 2] = scap_gcb_tx;
        /* show Scap CB */
        FTS_TEST_SAVE_INFO("scap_cb in normal diff mode:\n");
        show_data_mc_sc(scb_tmp);
        FTS_TEST_SAVE_INFO("GCB RX:%d,TX:%d\n", scap_gcb_rx, scap_gcb_tx);

        /* compare */
        tx_check = ((normal_diff_mode == 1) || (normal_diff_mode == 3));
        rx_check = ((normal_diff_mode == 2) || (normal_diff_mode == 3));
        error5_result->error_data_cnt = 0;
        for (i = 0; i < tdata->sc_node.node_num; i++) {
            if (0 == tdata->node_valid_sc[i])
                continue;

            if ((rx_check && (i < tdata->sc_node.rx_num)) ||
                (tx_check && (i >= tdata->sc_node.rx_num))) {

                if (fts_ftest->result_cb_normal_diff_max < scb_tmp[i])
                    fts_ftest->result_cb_normal_diff_max = scb_tmp[i];

                if (fts_ftest->result_cb_normal_diff_min > scb_tmp[i])
                    fts_ftest->result_cb_normal_diff_min = scb_tmp[i];

                if ((scb_tmp[i] < thr->scap_cb_normal_diff_min[i]) ||
                    (scb_tmp[i] > thr->scap_cb_normal_diff_max[i])) {
                    FTS_TEST_SAVE_ERR("test fail,CH%d=%5d,range=(%5d,%5d)\n",
                                      i + 1, scb_tmp[i],
                                      thr->scap_cb_normal_diff_min[i],
                                      thr->scap_cb_normal_diff_max[i]);
                    error5_result->error_data[error5_result->error_data_cnt].col = i + 1;
                    error5_result->error_data[error5_result->error_data_cnt].cur = scb_tmp[i];
                    error5_result->error_data[error5_result->error_data_cnt].min = thr->scap_cb_normal_diff_min[i];
                    error5_result->error_data[error5_result->error_data_cnt].max = thr->scap_cb_normal_diff_max[i];
                    error5_result->error_data_cnt++;
                    tmp5_result = false;
                }
            }
        }

        if (rx_check && ((scap_gcb_rx < thr->basic.scap_cb_normal_diff_gcb_min) ||
                         (scap_gcb_rx > thr->basic.scap_cb_normal_diff_gcb_max))) {
            FTS_TEST_SAVE_ERR("test fail,gcb_rx:%5d,range=(%5d,%5d)\n",
                              scap_gcb_rx,
                              thr->basic.scap_cb_normal_diff_gcb_min,
                              thr->basic.scap_cb_normal_diff_gcb_max);
            tmp5_result = false;
        }

        if (tx_check && ((scap_gcb_tx < thr->basic.scap_cb_normal_diff_gcb_min) ||
                         (scap_gcb_tx > thr->basic.scap_cb_normal_diff_gcb_max))) {
            FTS_TEST_SAVE_ERR("test fail,gcb_tx:%5d,range=(%5d,%5d)\n",
                              scap_gcb_tx,
                              thr->basic.scap_cb_normal_diff_gcb_min,
                              thr->basic.scap_cb_normal_diff_gcb_max);
            tmp5_result = false;
        }
        scb_cnt += (tdata->sc_node.node_num + tdata->sc_node.rx_num) * 2;
    }

    *result = tmp_result && tmp2_result && tmp3_result && tmp4_result && tmp5_result;
    FTS_TEST_FUNC_EXIT();
    return ret;
}

/*
 * start_scan - start to scan a frame
 */
static int start_scan_ft5883(int frame_num)
{
    int ret = 0;
    u8 addr = 0;
    u8 val = 0;
    u8 finish_val = 0;
    int times = 0;
    struct fts_test *tdata = fts_ftest;

    if ((NULL == tdata) || (NULL == tdata->func)) {
        FTS_TEST_SAVE_ERR("test/func is null\n");
        return -EINVAL;
    }

    addr = DEVIDE_MODE_ADDR;
    val = 0xC0;
    finish_val = 0x40;

    /* write register to start scan */
    ret = fts_test_write_reg(addr, val);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("write start scan mode fail\n");
        return ret;
    }

    //sys_delay(frame_num * FACTORY_TEST_DELAY / 2);
    /* Wait for the scan to complete */
    while (times++ < frame_num) {
        sys_delay(FACTORY_TEST_DELAY);

        ret = fts_test_read_reg(addr, &val);
        if ((ret >= 0) && (val == finish_val)) {
            break;
        } else
            FTS_TEST_DBG("reg%x=%x,retry:%d", addr, val, times);
    }

    if (times >= frame_num) {
        FTS_TEST_SAVE_ERR("scan timeout\n");
        return -EIO;
    }

    return 0;
}

static int get_noise_ft5883(struct fts_test *tdata, int *noise_data, u8 fre, u8 scan_mode, bool enable)
{
    int ret = 0;
    int byte_num = 0;
    FTS_TEST_FUNC_ENTER();

    ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, fre);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("set frequecy fail,ret=%d\n", ret);
        return ret;
    }

    /* wait fw state update */
    ret = wait_state_update(TEST_RETVAL_AA);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("wait state update fail\n");
        return ret;
    }

    if ( enable ) {
        ret = fts_test_write_reg(0x59, 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set 0x59 to 0x01 fail,ret=%d\n", ret);
            return ret;
        }
        sys_delay(FACTORY_TEST_DELAY);
    }

    ret = fts_test_write_reg(0x1B, scan_mode);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("set scan mode fail,ret=%d\n", ret);
        return ret;
    }

    ret = start_scan_ft5883(tdata->ic.mc_sc.thr.basic.noise_framenum);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("start_scan fail,ret=%d\n", ret);
        return ret;
    }

    ret = fts_test_write_reg(0x01, 0xAA);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("write 0x01 fail,ret=%d\n", ret);
        return ret;
    }

    byte_num = tdata->node.node_num * 2;
    FTS_TEST_SAVE_ERR("noise_data %p", noise_data);
    ret = read_mass_data(0xCE, byte_num, noise_data);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("read noise fail\n");
        return ret;
    }

    return 0;
}

static int get_null_noise(struct fts_test *tdata)
{
    int ret = 0;
    int *null_noise;
    int null_byte_num = 0;

    tdata->csv_item_cnt++;
    null_byte_num = tdata->node.rx_num * tdata->fre_num + 1;
    FTS_TEST_INFO("null noise num:%d", null_byte_num);
    null_noise = kzalloc(null_byte_num * sizeof(int), GFP_KERNEL);
    if (!null_noise) {
        FTS_TEST_ERROR("null_noise malloc fail");
        return -ENOMEM;
    }

    ret = fts_test_write_reg(0x01, 0xB0);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("write 0x01 fail,ret=%d\n", ret);
        goto err_null_noise;
    }

    ret = read_mass_data(0xCE, null_byte_num * 2, null_noise);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("read null noise fail\n");
        goto err_null_noise;
    }

    tdata->null_noise_max = null_noise[0];
    FTS_TEST_SAVE_INFO("null noise:%d\n", null_noise[0]);
    print_buffer(&null_noise[1], null_byte_num - 1, tdata->node.rx_num);
    ret = 0;

err_null_noise:
    kfree(null_noise);
    null_noise = NULL;
    return ret;
}

static int ft5883_rawdata_test(struct fts_test *tdata, bool *test_result)
{
    int ret = 0;
    //    int i = 0;
    int j = 0;
    int test_count = 0;
    int *temp_rawdata = NULL;
    int *rawdata = NULL;
    u8 fre = 0;
    u8 data_type = 0;
    bool result = false;
    int csv_item_cnt = tdata->csv_item_cnt;
    struct mc_sc_threshold *thr = &tdata->ic.mc_sc.thr;
    struct item_error_result *error_result = &tdata->rawdata_error_result;


    FTS_TEST_FUNC_ENTER();
    FTS_TEST_SAVE_INFO("\n============ Test Item: rawdata test\n");
    rawdata = tdata->item1_data;


    if (!rawdata || !thr->rawdata_h_min || !thr->rawdata_h_max) {
        FTS_TEST_SAVE_ERR("rawdata_h_min/max is null\n");
        ret = -EINVAL;
        goto test_end;
    }
    temp_rawdata = fts_malloc(tdata->node.node_num * sizeof(int));
    if (!temp_rawdata) {
        FTS_TEST_SAVE_ERR("memory temp_rawdata malloc fails");
        goto test_end;
    }

    for ( test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        result = false;
        memset(temp_rawdata, 0, tdata->node.node_num * sizeof(int));
        tdata->csv_item_cnt = csv_item_cnt;
        tdata->csv_item_cnt++;

        ret = enter_factory_mode();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("failed to enter factory mode,ret=%d\n", ret);
            goto test_err;
        }

        /* rawdata test in mapping mode */
        ret = mapping_switch(MAPPING);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("switch mapping fail,ret=%d\n", ret);
            goto test_err;
        }

        /* save origin value */
        ret = fts_test_read_reg(FACTORY_REG_DATA_TYPE, &data_type);
        if (ret) {
            FTS_TEST_SAVE_ERR("read 0xB5 fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(FACTORY_REG_FRE_LIST, &fre);
        if (ret) {
            FTS_TEST_SAVE_ERR("read 0x0A fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_write_reg(FACTORY_REG_DATA_TYPE, 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("write 0x01 to 0xB5 fail,ret=%d\n", ret);
            goto restore_reg;
        }

        /* set frequecy high */
        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, thr->basic.rawdata_fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set frequecy fail,ret=%d\n", ret);
            goto restore_reg;
        }

        /* wait fw state update */
        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            goto restore_reg;
        }

        /*********************GET RAWDATA*********************/
        ret = get_rawdata(temp_rawdata);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("get rawdata 0 fail,ret=%d\n", ret);
            goto restore_reg;
        }

        ret = get_rawdata_ft5883(tdata, rawdata);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("get rawdata 1 fail,ret=%d\n", ret);
            goto restore_reg;
        }


        fts_ftest->result_rawdata_max = 0;
        fts_ftest->result_rawdata_min = 0xffff;
        for (j = 0; j < tdata->node.node_num; j++) {
            if (fts_ftest->result_rawdata_max < rawdata[j])
                fts_ftest->result_rawdata_max = rawdata[j];

            if (fts_ftest->result_rawdata_min > rawdata[j])
                fts_ftest->result_rawdata_min = rawdata[j];
        }

        /* show test data */
        show_data(rawdata, false);

        /* compare */
        result = compare_array_new(error_result, rawdata,
                                   thr->rawdata_h_min,
                                   thr->rawdata_h_max,
                                   false);

restore_reg:
        /* set the origin value */
        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore reg0A fail,ret=%d\n", ret);
        }

        /* wait fw state update */
        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
        }

        ret = fts_test_write_reg(FACTORY_REG_DATA_TYPE, data_type);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore reg5B fail,ret=%d\n", ret);
        }

test_err:

        if (ret < 0) {
            fts_reset_proc_for_test(200);
            continue;
        } else if (result)
            break;
    }

test_end:
    fts_free(temp_rawdata);
    if (result) {
        *test_result = true;
        FTS_TEST_SAVE_INFO("------ rawdata test PASS\n");
    } else {
        *test_result = false;
        FTS_TEST_SAVE_INFO("------ rawdata test NG\n");
    }

    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int ft5883_uniformity_test(struct fts_test *tdata, bool *test_result)
{
    int ret = 0;
    int row = 0;
    int col = 1;
    int i = 0;
    int deviation = 0;
    int max = 0;
    int min = 0;
    int uniform = 0;
    int *rawdata = NULL;
    int *rawdata_linearity = NULL;
    int *rl_tmp = NULL;
    int rl_cnt = 0;
    int offset = 0;
    int offset2 = 0;
    int tx_num = 0;
    int rx_num = 0;
    struct mc_sc_threshold *thr = &fts_ftest->ic.mc_sc.thr;
    bool result = false;
    bool result2 = false;
    bool result3 = false;
    int test_count = 0;
    u8 fre = 0;
    u8 data_type = 0;
    struct item_error_result *error_result = &tdata->tx_linearity_error_result;
    struct item_error_result *error2_result = &tdata->rx_linearity_error_result;


    FTS_TEST_FUNC_ENTER();
    FTS_TEST_SAVE_INFO("\n============ Test Item: rawdata unfiormity test\n");

    tx_num = tdata->node.tx_num;
    rx_num = tdata->node.rx_num;
    rawdata = fts_malloc(tdata->node.node_num * sizeof(int));
    if (!rawdata) {
        FTS_TEST_SAVE_ERR("memory temp_rawdata malloc fails");
        goto test_err;
    }

    for ( test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        ret = enter_factory_mode();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("failed to enter factory mode,ret=%d\n", ret);
            goto test_err0;
        }

        /* rawdata test in mapping mode */
        ret = mapping_switch(MAPPING);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("switch mapping fail,ret=%d\n", ret);
            goto test_err0;
        }

        /* save origin value */
        ret = fts_test_read_reg(FACTORY_REG_DATA_TYPE, &data_type);
        if (ret) {
            FTS_TEST_SAVE_ERR("read 0xB5 fail,ret=%d\n", ret);
            goto test_err0;
        }

        ret = fts_test_read_reg(FACTORY_REG_FRE_LIST, &fre);
        if (ret) {
            FTS_TEST_SAVE_ERR("read 0x0A fail,ret=%d\n", ret);
            goto test_err0;
        }

        ret = fts_test_write_reg(FACTORY_REG_DATA_TYPE, 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("write 0x01 to 0xB5 fail,ret=%d\n", ret);
            goto restore_reg;
        }

        /* set frequecy high */
        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, thr->basic.uniformity_fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set frequecy fail,ret=%d\n", ret);
            goto restore_reg;
        }

        /* wait fw state update */
        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            goto restore_reg;
        }

        /*********************GET RAWDATA*********************/
        ret = get_rawdata(rawdata);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("get uniformity rawdata 0 fail,ret=%d\n", ret);
            goto restore_reg;
        }
        memset(rawdata, 0, tdata->node.node_num * sizeof(int));

        ret = get_rawdata_ft5883(tdata, rawdata);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("get uniformity rawdata 1 fail,ret=%d\n", ret);
            goto restore_reg;
        }

restore_reg:
        /* set the origin value */
        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore reg0A fail,ret=%d\n", ret);
        }

        /* wait fw state update */
        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
        }

        ret = fts_test_write_reg(FACTORY_REG_DATA_TYPE, data_type);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore reg5B fail,ret=%d\n", ret);
        }

test_err0:

        if (ret < 0) {
            fts_reset_proc_for_test(200);
            continue;
        } else
            break;
    }

    rawdata_linearity = tdata->item2_data;
    if (!rawdata_linearity) {
        FTS_TEST_SAVE_ERR("rawdata_linearity buffer fail");
        ret = -ENOMEM;
        goto test_err;
    }

    if (!thr->tx_linearity_max || !thr->rx_linearity_max
        || !tdata->node_valid) {
        FTS_TEST_SAVE_ERR("tx/rx_lmax/node_valid is null\n");
        ret = -EINVAL;
        goto test_err;
    }

    print_buffer(rawdata, tdata->node.node_num, tdata->node.rx_num);

    result = true;
    if (thr->basic.uniformity_check_tx) {
        FTS_TEST_SAVE_INFO("Check Tx Linearity\n");
        tdata->csv_item_cnt++;
        rl_tmp = rawdata_linearity + rl_cnt;
        for (row = 0; row < tx_num; row++) {
            for (col = 1; col <  rx_num; col++) {
                offset = row * rx_num + col;
                offset2 = row * rx_num + col - 1;
                deviation = abs( rawdata[offset] - rawdata[offset2]);
                max = max(rawdata[offset], rawdata[offset2]);
                max = max ? max : 1;
                rl_tmp[offset] = 100 * deviation / max;
            }
        }
        /* show data in result.txt */
        FTS_TEST_SAVE_INFO(" Tx Linearity:\n");
        show_data(rl_tmp, false);
        FTS_TEST_SAVE_INFO("\n" );

        /* compare */
        result = compare_array_new(error_result, rl_tmp,
                                   thr->tx_linearity_min,
                                   thr->tx_linearity_max,
                                   false);
        fts_ftest->result_tx_linearity_max = 0;
        fts_ftest->result_tx_linearity_min = 0xffff;
        for (i = 0; i < tdata->node.node_num; i++) {
            if (fts_ftest->result_tx_linearity_max < rl_tmp[i])
                fts_ftest->result_tx_linearity_max = rl_tmp[i];

            if (fts_ftest->result_tx_linearity_min > rl_tmp[i])
                fts_ftest->result_tx_linearity_min = rl_tmp[i];
        }
        rl_cnt += tdata->node.node_num;
    }

    result2 = true;
    if (thr->basic.uniformity_check_rx) {
        FTS_TEST_SAVE_INFO("Check Rx Linearity\n");
        tdata->csv_item_cnt++;
        rl_tmp = rawdata_linearity + rl_cnt;
        for (row = 1; row < tx_num; row++) {
            for (col = 0; col < rx_num; col++) {
                offset = row * rx_num + col;
                offset2 = (row - 1) * rx_num + col;
                deviation = abs(rawdata[offset] - rawdata[offset2]);
                max = max(rawdata[offset], rawdata[offset2]);
                max = max ? max : 1;
                rl_tmp[offset] = 100 * deviation / max;
            }
        }

        FTS_TEST_SAVE_INFO("Rx Linearity:\n");
        show_data(rl_tmp, false);
        FTS_TEST_SAVE_INFO("\n");

        /* compare */
        result2 = compare_array_new(error2_result, rl_tmp,
                                    thr->rx_linearity_min,
                                    thr->rx_linearity_max,
                                    false);
        fts_ftest->result_rx_linearity_max = 0;
        fts_ftest->result_rx_linearity_min = 0xffff;
        for (i = 0; i < tdata->node.node_num; i++) {
            if (fts_ftest->result_rx_linearity_max < rl_tmp[i])
                fts_ftest->result_rx_linearity_max = rl_tmp[i];

            if (fts_ftest->result_rx_linearity_min > rl_tmp[i])
                fts_ftest->result_rx_linearity_min = rl_tmp[i];
        }
        rl_cnt += tdata->node.node_num;
    }

    result3 = true;
    if (thr->basic.uniformity_check_min_max) {
        FTS_TEST_SAVE_INFO("Check Min/Max\n") ;
        min = 100000;
        max = -100000;
        for (i = 0; i < tdata->node.node_num; i++) {
            if (0 == tdata->node_valid[i])
                continue;
            min = min(min, rawdata[i]);
            max = max(max, rawdata[i]);
        }
        max = !max ? 1 : max;
        uniform = 100 * abs(min) / abs(max);

        fts_ftest->result_uniformity_min = min;
        fts_ftest->result_uniformity_max = max;
        fts_ftest->result_uniformity_min_max_hole = uniform;
        FTS_TEST_SAVE_INFO("min:%d, max:%d, get value of min/max:%d\n",
                           min, max, uniform);
        if (uniform < thr->basic.uniformity_min_max_hole) {
            result3 = false;
            FTS_TEST_SAVE_ERR("min_max out of range, set value: %d\n",
                              thr->basic.uniformity_min_max_hole);
        }
    }

test_err:
    if (rawdata) {
        fts_free(rawdata);
        rawdata = NULL;
    }
    if (result && result2 && result3) {
        *test_result = true;
        FTS_TEST_SAVE_INFO("uniformity test is OK\n");
    } else {
        *test_result = false;
        FTS_TEST_SAVE_ERR("uniformity test is NG\n");
    }

    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int ft5883_scap_cb_test(struct fts_test *tdata, bool *test_result)
{
    int ret = 0;
    u8 sc_mode = 0;
    bool tmp_result = false;
    int *scap_cb = NULL;
    int test_count = 0;
    int csv_item_cnt = tdata->csv_item_cnt;

    FTS_TEST_FUNC_ENTER();
    FTS_TEST_SAVE_INFO("\n============ Test Item: Scap CB Test\n");
    scap_cb = tdata->item3_data;

    if (!scap_cb) {
        FTS_TEST_SAVE_ERR("scap_cb fails");
        ret = -EINVAL;
        goto test_end;
    }

    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        tdata->csv_item_cnt = csv_item_cnt;
        tdata->csv_item_scb = 0;
        tmp_result = false;
        memset(scap_cb, 0 , (tdata->sc_node.node_num + tdata->sc_node.rx_num + 1) * sizeof(int) * 10);
        ret = enter_factory_mode();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("enter factory mode fail,ret=%d\n", ret);
            goto test_err;
        }

        /* SCAP CB is in no-mapping mode */
        ret = mapping_switch(NO_MAPPING);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("switch no-mapping fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(FACTORY_REG_MC_SC_MODE, &sc_mode);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read sc_mode fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = scap_cb_ccbypass(tdata, scap_cb, &tmp_result);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("scap_cb fail,ret:%d", ret);
        }

        ret = fts_test_write_reg(FACTORY_REG_MC_SC_MODE, sc_mode); /* set the origin value */
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore sc mode fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
        }

test_err:
        if (ret < 0) {
            fts_reset_proc_for_test(200);
            continue;
        } else if (tmp_result)
            break;
    }

test_end:

    if (tmp_result) {
        *test_result = true;
        FTS_TEST_SAVE_INFO("\n------ scap cb test PASS\n");
    } else {
        *test_result = false;
        FTS_TEST_SAVE_ERR("\n------ scap cb test NG\n");
    }

    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int ft5883_scap_rawdata_test(struct fts_test *tdata, bool *test_result)
{
    int ret = 0;
    int i = 0;
    bool tmp_result = false;
    bool tmp2_result = false;
    bool tmp3_result = false;
    bool tmp4_result = false;
    bool tmp5_result = false;
    bool fw_wp_check = false;
    bool tx_check = false;
    bool rx_check = false;
    int *scap_rawdata = NULL;
    int *srawdata_tmp = NULL;
    int srawdata_cnt = 0;
    u8 wc_sel = 0;
    u8 hc_sel = 0;
    uint8_t sdt_mode = 0;
    uint8_t hybrid_mode = 0;
    uint8_t normal_diff_mode = 0;
    u8 data_type = 0;
    int test_count = 0;
    int csv_item_cnt = tdata->csv_item_cnt;
    struct mc_sc_threshold *thr = &tdata->ic.mc_sc.thr;
    struct item_error_result *error_result = &tdata->scap_rawdata_on_error_result;
    struct item_error_result *error2_result = &tdata->scap_rawdata_off_error_result;
    struct item_error_result *error3_result = &tdata->scap_rawdata_sdt_error_result;
    struct item_error_result *error4_result = &tdata->scap_rawdata_hybrid_error_result;
    struct item_error_result *error5_result = &tdata->scap_rawdata_normal_diff_error_result;
    int byte_num = tdata->sc_node.node_num * 2;
    int temp_byte_num = 0;
    u8 fre = 0;

    FTS_TEST_FUNC_ENTER();
    FTS_TEST_SAVE_INFO("\n============ Test Item: Scap Rawdata Test\n");
    scap_rawdata = tdata->item4_data;

    if (!scap_rawdata) {
        FTS_TEST_SAVE_ERR("scap rawdata fails");
        ret = -EINVAL;
        goto test_end;
    }

    if (!thr->scap_rawdata_on_min || !thr->scap_rawdata_on_max
        || !thr->scap_rawdata_off_min || !thr->scap_rawdata_off_max
        || !thr->scap_rawdata_sdt_min || !thr->scap_rawdata_sdt_max
        || !thr->scap_rawdata_hybrid_min || !thr->scap_rawdata_hybrid_max
        || !thr->scap_rawdata_normal_diff_min || !thr->scap_rawdata_normal_diff_max) {
        FTS_TEST_SAVE_ERR("scap_rawdata_on/off/hi_min/max is null\n");
        ret = -EINVAL;
        goto test_end;
    }

    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        tdata->csv_item_cnt = csv_item_cnt;
        tdata->csv_item_sraw = 0;
        tmp_result = false;
        tmp2_result = false;
        tmp3_result = false;
        tmp4_result = false;
        tmp5_result = false;
        srawdata_cnt = 0;
        memset(scap_rawdata, 0, (tdata->sc_node.node_num +  tdata->sc_node.rx_num +1)* sizeof(int) * 5);
        ret = enter_factory_mode();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("enter factory mode fail,ret=%d\n", ret);
            goto test_err;
        }

        /* SCAP RAWDATA is in no-mapping mode */
        ret = mapping_switch(NO_MAPPING);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("switch no-mapping fail,ret=%d\n", ret);
            goto test_err;
        }

        /* get waterproof channel select */
        ret = fts_test_read_reg(FACTORY_REG_FRE_LIST, &fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read 0x0A fail,ret=%d\n", ret);
            goto test_err;
        }
        FTS_TEST_SAVE_INFO("scap_rawdata origin value fre:0x%x\n", fre);

        ret = fts_test_read_reg(FACTORY_REG_WC_SEL, &wc_sel);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read water_channel_sel fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(FACTORY_REG_HC_SEL, &hc_sel);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read high_channel_sel fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(FACTORY_REG_DATA_TYPE, &data_type);
        if (ret) {
            FTS_TEST_SAVE_ERR("read 0x5B fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_write_reg(FACTORY_REG_DATA_TYPE, 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set raw type fail,ret=%d\n", ret);
            goto restore_reg;
        }

        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, 0x00);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set frequecy fail,ret=%d\n", ret);
            goto restore_reg;
        }

        /* wait fw state update */
        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            goto restore_reg;
        }

        /* scan rawdata */
        ret = start_scan();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("scan scap rawdata fail\n");
            goto restore_reg;
        }

        ret = start_scan();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("scan scap rawdata(2) fail\n");
            goto restore_reg;
        }

        /* water proof on check */
        tmp_result = true;
        fw_wp_check = get_fw_wp(wc_sel, WATER_PROOF_ON);
        if (thr->basic.scap_rawdata_wp_on_check && fw_wp_check) {
            tdata->csv_item_cnt++;
            tdata->csv_item_sraw |= 0x01;
            srawdata_tmp = scap_rawdata + srawdata_cnt;
            ret = get_rawdata_mc_sc_ft5883(WATER_PROOF_ON, srawdata_tmp, byte_num);
            if (ret < 0) {
                FTS_TEST_SAVE_ERR("get scap(WP_ON) rawdata fail\n");
                goto restore_reg;
            }

            FTS_TEST_SAVE_INFO("scap_rawdata in waterproof on mode:\n");
            show_data_mc_sc(srawdata_tmp);

            /* compare */
            tx_check = get_fw_wp(wc_sel, WATER_PROOF_ON_TX);
            rx_check = get_fw_wp(wc_sel, WATER_PROOF_ON_RX);
            error_result->error_data_cnt = 0;
            for (i = 0; i < tdata->sc_node.node_num; i++) {
                if (0 == tdata->node_valid_sc[i])
                    continue;

                if ((i == 0) || (i == tdata->sc_node.rx_num))
                    continue;

                if ((rx_check && (i < tdata->sc_node.rx_num)) || (tx_check && (i >= tdata->sc_node.rx_num))) {
                    if (fts_ftest->result_scap_rawdata_on_max < srawdata_tmp[i])
                        fts_ftest->result_scap_rawdata_on_max = srawdata_tmp[i];
                    if (fts_ftest->result_scap_rawdata_on_min > srawdata_tmp[i])
                        fts_ftest->result_scap_rawdata_on_min = srawdata_tmp[i];
                    if ((srawdata_tmp[i] < thr->scap_rawdata_on_min[i]) || (srawdata_tmp[i] > thr->scap_rawdata_on_max[i])) {
                        FTS_TEST_SAVE_ERR("test fail,CH%d=%5d,range=(%5d,%5d)\n", i + 1, srawdata_tmp[i], thr->scap_rawdata_on_min[i],
                                          thr->scap_rawdata_on_max[i]);
                        error_result->error_data[error_result->error_data_cnt].col = i + 1;
                        error_result->error_data[error_result->error_data_cnt].cur = srawdata_tmp[i];
                        error_result->error_data[error_result->error_data_cnt].min = thr->scap_rawdata_on_min[i];
                        error_result->error_data[error_result->error_data_cnt].max = thr->scap_rawdata_on_max[i];
                        error_result->error_data_cnt++;
                        tmp_result = false;
                    }
                }
            }

            srawdata_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        /* water proof off check */
        tmp2_result = true;
        fw_wp_check = get_fw_wp(wc_sel, WATER_PROOF_OFF);
        if (thr->basic.scap_rawdata_wp_off_check && fw_wp_check) {
            tdata->csv_item_cnt++;
            tdata->csv_item_sraw |= 0x02;
            srawdata_tmp = scap_rawdata + srawdata_cnt;
            ret = get_rawdata_mc_sc_ft5883(WATER_PROOF_OFF, srawdata_tmp, byte_num);
            if (ret < 0) {
                FTS_TEST_SAVE_ERR("get scap(WP_OFF) rawdata fail\n");
                goto restore_reg;
            }

            FTS_TEST_SAVE_INFO("scap_rawdata in waterproof off mode:\n");
            show_data_mc_sc(srawdata_tmp);

            /* compare */
            tx_check = get_fw_wp(wc_sel, WATER_PROOF_OFF_TX);
            rx_check = get_fw_wp(wc_sel, WATER_PROOF_OFF_RX);
            error2_result->error_data_cnt = 0;
            for (i = 0; i < tdata->sc_node.node_num; i++) {
                if (0 == tdata->node_valid_sc[i])
                    continue;

                if ((i == 0) || (i == tdata->sc_node.rx_num))
                    continue;

                if ((rx_check && (i < tdata->sc_node.rx_num)) || (tx_check && (i >= tdata->sc_node.rx_num))) {
                    if (fts_ftest->result_scap_rawdata_off_max < srawdata_tmp[i])
                        fts_ftest->result_scap_rawdata_off_max = srawdata_tmp[i];

                    if (fts_ftest->result_scap_rawdata_off_min > srawdata_tmp[i])
                        fts_ftest->result_scap_rawdata_off_min = srawdata_tmp[i];
                    if ((srawdata_tmp[i] < thr->scap_rawdata_off_min[i]) ||
                        (srawdata_tmp[i] > thr->scap_rawdata_off_max[i])) {
                        FTS_TEST_SAVE_ERR("test fail,CH%d=%5d,range=(%5d,%5d)\n",
                                          i + 1, srawdata_tmp[i],
                                          thr->scap_rawdata_off_min[i],
                                          thr->scap_rawdata_off_max[i]);
                        error2_result->error_data[error2_result->error_data_cnt].col = i + 1;
                        error2_result->error_data[error2_result->error_data_cnt].cur = srawdata_tmp[i];
                        error2_result->error_data[error2_result->error_data_cnt].min = thr->scap_rawdata_off_min[i];
                        error2_result->error_data[error2_result->error_data_cnt].max = thr->scap_rawdata_off_max[i];
                        error2_result->error_data_cnt++;
                        tmp2_result = false;
                    }
                }
            }
            srawdata_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        /*sdt check */
        tmp3_result = true;
        sdt_mode = (hc_sel & 0x03);
        if ((thr->basic.scap_rawdata_sdt_check && sdt_mode) && (sdt_mode != 0x01)) {
            if (sdt_mode == 0x02) {
                temp_byte_num = tdata->sc_node.rx_num * 2;
            } else {
                temp_byte_num = tdata->sc_node.rx_num * 2 * 2;
            }
            tdata->csv_item_cnt++;
            tdata->csv_item_sraw |= 0x04;
            srawdata_tmp = scap_rawdata + srawdata_cnt;
            ret = get_rawdata_mc_sc_ft5883(HIGH_SENSITIVITY, srawdata_tmp, temp_byte_num);
            if (ret < 0) {
                FTS_TEST_SAVE_ERR("get scap(SDT) rawdata fail\n");
                goto restore_reg;
            }

            FTS_TEST_SAVE_INFO("scap_rawdata in SDT mode:\n");
            print_buffer(srawdata_tmp, temp_byte_num, tdata->sc_node.rx_num);

            /* compare */
            tx_check = ((sdt_mode == 1) || (sdt_mode == 3));
            rx_check = ((sdt_mode == 2) || (sdt_mode == 3));
            error3_result->error_data_cnt = 0;
            for (i = 0; i < tdata->sc_node.node_num; i++) {
                if (0 == tdata->node_valid_sc[i])
                    continue;

                if ((i == 0) || (i == tdata->sc_node.rx_num))
                    continue;

                if ((rx_check && (i < tdata->sc_node.rx_num)) || (tx_check && (i >= tdata->sc_node.rx_num))) {
                    if (fts_ftest->result_scap_rawdata_sdt_max < srawdata_tmp[i])
                        fts_ftest->result_scap_rawdata_sdt_max = srawdata_tmp[i];

                    if (fts_ftest->result_scap_rawdata_sdt_min > srawdata_tmp[i])
                        fts_ftest->result_scap_rawdata_sdt_min = srawdata_tmp[i];
                    if ((srawdata_tmp[i] < thr->scap_rawdata_sdt_min[i]) ||
                        (srawdata_tmp[i] > thr->scap_rawdata_sdt_max[i])) {
                        FTS_TEST_SAVE_ERR("test fail,CH%d=%5d,range=(%5d,%5d)\n",
                                          i + 1, srawdata_tmp[i],
                                          thr->scap_rawdata_sdt_min[i],
                                          thr->scap_rawdata_sdt_max[i]);
                        error3_result->error_data[error3_result->error_data_cnt].col = i + 1;
                        error3_result->error_data[error3_result->error_data_cnt].cur = srawdata_tmp[i];
                        error3_result->error_data[error3_result->error_data_cnt].min = thr->scap_rawdata_sdt_min[i];
                        error3_result->error_data[error3_result->error_data_cnt].max = thr->scap_rawdata_sdt_max[i];
                        error3_result->error_data_cnt++;
                        tmp3_result = false;
                    }
                }
            }
            srawdata_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        } else if ((thr->basic.scap_rawdata_sdt_check && sdt_mode) && (sdt_mode == 0x01)) {
            FTS_TEST_SAVE_ERR("sdt mode is : 0x%x\n", sdt_mode);
            tmp3_result = false;
        }

        /*hybrid check */
        tmp4_result = true;
        hybrid_mode = ((hc_sel >> 2) & 0x03);
        if (thr->basic.scap_rawdata_hybrid_check && hybrid_mode) {
            tdata->csv_item_cnt++;
            tdata->csv_item_sraw |= 0x08;
            srawdata_tmp = scap_rawdata + srawdata_cnt;
            ret = get_rawdata_mc_sc_ft5883(HOV, srawdata_tmp, byte_num);
            if (ret < 0) {
                FTS_TEST_SAVE_ERR("get scap(hybrid) rawdata fail\n");
                goto restore_reg;
            }

            FTS_TEST_SAVE_INFO("scap_rawdata in hybrid mode:\n");
            show_data_mc_sc(srawdata_tmp);

            /* compare */
            tx_check = ((hybrid_mode == 1) || (hybrid_mode == 3));
            rx_check = ((hybrid_mode == 2) || (hybrid_mode == 3));
            error4_result->error_data_cnt = 0;
            for (i = 0; i < tdata->sc_node.node_num; i++) {
                if (0 == tdata->node_valid_sc[i])
                    continue;

                if ((i == 0) || (i == tdata->sc_node.rx_num))
                    continue;

                if (fts_ftest->result_scap_rawdata_hybrid_max < srawdata_tmp[i])
                    fts_ftest->result_scap_rawdata_hybrid_max = srawdata_tmp[i];

                if (fts_ftest->result_scap_rawdata_hybrid_min > srawdata_tmp[i])
                    fts_ftest->result_scap_rawdata_hybrid_min = srawdata_tmp[i];
                if ((srawdata_tmp[i] < thr->scap_rawdata_hybrid_min[i]) ||
                    (srawdata_tmp[i] > thr->scap_rawdata_hybrid_max[i])) {
                    FTS_TEST_SAVE_ERR("test fail,CH%d=%5d,range=(%5d,%5d)\n",
                                      i + 1, srawdata_tmp[i],
                                      thr->scap_rawdata_hybrid_min[i],
                                      thr->scap_rawdata_hybrid_max[i]);
                    error4_result->error_data[error4_result->error_data_cnt].col = i + 1;
                    error4_result->error_data[error4_result->error_data_cnt].cur = srawdata_tmp[i];
                    error4_result->error_data[error4_result->error_data_cnt].min = thr->scap_rawdata_hybrid_min[i];
                    error4_result->error_data[error4_result->error_data_cnt].max = thr->scap_rawdata_hybrid_max[i];
                    error4_result->error_data_cnt++;
                    tmp4_result = false;
                }
            }
            srawdata_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        /*normal diff mode*/
        tmp5_result = true;
        normal_diff_mode = ((hc_sel >> 4) & 0x03);
        if (thr->basic.scap_rawdata_normal_diff_check && normal_diff_mode) {
            tdata->csv_item_cnt++;
            tdata->csv_item_sraw |= 0x10;
            srawdata_tmp = scap_rawdata + srawdata_cnt;
            ret = get_rawdata_mc_sc_ft5883(NORMAL_DIFF, srawdata_tmp, byte_num);
            if (ret < 0) {
                FTS_TEST_SAVE_ERR("get scap(normal diff) rawdata fail\n");
                goto restore_reg;
            }

            FTS_TEST_SAVE_INFO("scap_rawdata in normal diff mode:\n");
            show_data_mc_sc(srawdata_tmp);

            /* compare */
            tx_check = ((normal_diff_mode == 1) || (normal_diff_mode == 3));
            rx_check = ((normal_diff_mode == 2) || (normal_diff_mode == 3));
            error5_result->error_data_cnt = 0;
            for (i = 0; i < tdata->sc_node.node_num; i++) {
                if (0 == tdata->node_valid_sc[i])
                    continue;

                if ((i == 0) || (i == tdata->sc_node.rx_num))
                    continue;

                if (fts_ftest->result_scap_rawdata_normal_diff_max < srawdata_tmp[i])
                    fts_ftest->result_scap_rawdata_normal_diff_max = srawdata_tmp[i];

                if (fts_ftest->result_scap_rawdata_normal_diff_min > srawdata_tmp[i])
                    fts_ftest->result_scap_rawdata_normal_diff_min = srawdata_tmp[i];
                if ((srawdata_tmp[i] < thr->scap_rawdata_normal_diff_min[i]) ||
                    (srawdata_tmp[i] > thr->scap_rawdata_normal_diff_max[i])) {
                    FTS_TEST_SAVE_ERR("test fail,CH%d=%5d,range=(%5d,%5d)\n",
                                      i + 1, srawdata_tmp[i],
                                      thr->scap_rawdata_normal_diff_min[i],
                                      thr->scap_rawdata_normal_diff_max[i]);
                    error5_result->error_data[error5_result->error_data_cnt].col = i + 1;
                    error5_result->error_data[error5_result->error_data_cnt].cur = srawdata_tmp[i];
                    error5_result->error_data[error5_result->error_data_cnt].min = thr->scap_rawdata_normal_diff_min[i];
                    error5_result->error_data[error5_result->error_data_cnt].max = thr->scap_rawdata_normal_diff_max[i];
                    error5_result->error_data_cnt++;
                    tmp5_result = false;
                }
            }
            srawdata_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

restore_reg:
        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set frequecy fail,ret=%d\n", ret);
        }

        /* wait fw state update */
        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
        }

        ret = fts_test_write_reg(FACTORY_REG_DATA_TYPE, data_type);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set raw type fail,ret=%d\n", ret);
        }
test_err:
        if (ret < 0) {
            fts_reset_proc_for_test(200);
            continue;
        } else if (tmp_result && tmp2_result && tmp3_result && tmp4_result && tmp5_result)
            break;

    }
test_end:

    if (tmp_result && tmp2_result && tmp3_result && tmp4_result && tmp5_result) {
        *test_result = true;
        FTS_TEST_SAVE_INFO("\n------ scap rawdata test PASS\n");
    } else {
        *test_result = false;
        FTS_TEST_SAVE_INFO("\n------ scap rawdata test NG\n");
    }

    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int ft5883_short_test(struct fts_test *tdata, bool *test_result)
{
    int ret = 0;
    int ch_num = 0;
    int i = 0;
    int short_res[SC_NUM_MAX + 1] = { 0 };
    int short_res_offset[SC_NUM_MAX + 1] = { 0 };
    u8 ab_ch[SC_NUM_MAX + 1] = { 0 };
    bool ca_result = false;
    int test_count = 0;

    FTS_TEST_FUNC_ENTER();
    FTS_TEST_SAVE_INFO("\n============ Test Item: Short Test\n");
    ch_num = tdata->sc_node.tx_num + tdata->sc_node.rx_num;

    if (ch_num >= SC_NUM_MAX) {
        FTS_TEST_SAVE_ERR("sc_node ch_num(%d)>max(%d)", ch_num, SC_NUM_MAX);
        goto test_end;
    }

    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        ca_result = false;
        for (i = 0; i < (SC_NUM_MAX + 1); i++) {
            short_res[i] = 0;
            ab_ch[i] = 0;
        }
        ret = enter_factory_mode();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("enter factory mode fail,ret=%d\n", ret);
            goto test_err;
        }

        /* short is in no-mapping mode */
        ret = mapping_switch(NO_MAPPING);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("switch no-mapping fail,ret=%d\n", ret);
            goto test_err;
        }

        /* get short resistance and exceptional channel */
        ret = short_test_ch_to_all(tdata, short_res, short_res_offset, ab_ch, &ca_result);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("short test of channel to all fails\n");
            goto test_err;
        }

test_err:
        ret = fts_test_write_reg(FACTROY_REG_SHORT2_TEST_STATE, 0x03);
        if (ret < 0) {
            FTS_TEST_SAVE_INFO("write short state c3 03 fail");
        }

        sys_delay(50);

        if (ret < 0) {
            fts_reset_proc_for_test(200);
            continue;
        } else if (ca_result)
            break;

    }
test_end:
    if (ca_result) {
        FTS_TEST_SAVE_INFO("------ short test PASS\n");
        *test_result = true;
    } else {
        FTS_TEST_SAVE_ERR("------ short test NG\n");
        *test_result = false;
        FTS_TEST_DBG("------ short test NG");
    }

    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int ft5883_initial_rawdata_test(struct fts_test *tdata, bool *test_result)
{
    int ret = 0;
    bool tmp_result = false;
    int i = 0;
    //    int j = 0;
    u8 fre = 0;
    u8 g_cb = 0;
    u8 data_type = 0;
    int *initial_rawdata = NULL;
    int *temp_initial_rawdata = NULL;
    int test_count = 0;
    int csv_item_cnt = tdata->csv_item_cnt;
    struct mc_sc_threshold *thr = &tdata->ic.mc_sc.thr;
    struct item_error_result *error_result = &tdata->initial_rawdata_error_result;

    FTS_TEST_FUNC_ENTER();
    FTS_TEST_SAVE_INFO("\n============ Test Item: Initial Rawdata Test\n");
    initial_rawdata = tdata->item5_data;

    if (!initial_rawdata || !thr->initial_rawdata_min || !thr->initial_rawdata_max) {
        FTS_TEST_SAVE_ERR("initial_rawdata_min/max is null\n");
        ret = -EINVAL;
        goto test_end;
    }

    temp_initial_rawdata = fts_malloc(tdata->node.node_num * sizeof(int));
    if (!temp_initial_rawdata) {
        FTS_TEST_SAVE_ERR("memory temp_initial_rawdata malloc fails");
        goto test_err;
    }

    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        tdata->csv_item_cnt = csv_item_cnt;
        tdata->csv_item_cnt++;
        tmp_result = false;
        memset(initial_rawdata, 0, tdata->node.node_num * sizeof(int));
        ret = enter_factory_mode();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("failed to enter factory mode,ret=%d\n", ret);
            goto test_err;
        }

        /* Initial Rawdata test in mapping mode */
        ret = mapping_switch(MAPPING);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("switch mapping fail,ret=%d\n", ret);
            goto test_err;
        }

        /* save origin value */
        ret = fts_test_read_reg(FACTORY_REG_FRE_LIST, &fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read 0x0A fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(FACTORY_REG_DATA_TYPE, &data_type);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read 0x5B fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(FACTORY_REG_GCB, &g_cb);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read regBD fail,ret=%d\n", ret);
            goto test_err;
        }

        /* set frequecy high */
        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, thr->basic.initialRawdata_fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set frequecy fail,ret=%d\n", ret);
            goto restore_reg;
        }

        /* wait fw state update */
        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            goto restore_reg;
        }

        ret = fts_test_write_reg(FACTORY_REG_DATA_TYPE, 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set raw type fail,ret=%d\n", ret);
            goto restore_reg;
        }

        ret = fts_test_write_reg(FACTORY_REG_GCB, 0x00);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set fir fail,ret=%d\n", ret);
            goto restore_reg;
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            goto restore_reg;
        }

        /* get rawdata */
        ret = get_rawdata(temp_initial_rawdata);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("get rawdata fail\n");
            goto restore_reg;
        }

        ret = get_rawdata_ft5883(tdata, initial_rawdata);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("get rawdata fail,ret=%d\n", ret);
            goto restore_reg;
        }

        fts_ftest->result_initial_rawdata_max = 0;
        fts_ftest->result_initial_rawdata_min = 0xffff;
        for (i = 0; i < tdata->node.node_num; i++) {
            if (fts_ftest->result_initial_rawdata_max < initial_rawdata[i])
                fts_ftest->result_initial_rawdata_max = initial_rawdata[i];

            if (fts_ftest->result_initial_rawdata_min > initial_rawdata[i])
                fts_ftest->result_initial_rawdata_min = initial_rawdata[i];
        }

        /* show test data */
        show_data(initial_rawdata, false);

        /* compare */
        tmp_result = compare_array_new(error_result, initial_rawdata,
                                       thr->initial_rawdata_min,
                                       thr->initial_rawdata_max,
                                       false);

restore_reg:
        /* set the origin value */
        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore 0x0A fail,ret=%d\n", ret);
        }

        /* wait fw state update */
        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
        }

        ret = fts_test_write_reg(FACTORY_REG_DATA_TYPE, data_type);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set raw type fail,ret=%d\n", ret);
        }

        ret = fts_test_write_reg(FACTORY_REG_GCB, g_cb);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore 0xBD fail,ret=%d\n", ret);
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
        }

test_err:
        if (ret < 0) {
            fts_reset_proc_for_test(200);
            continue;
        } else if (tmp_result)
            break;
    }

test_end:
    if (temp_initial_rawdata)
        fts_free_proc(temp_initial_rawdata);
    /* result */
    if (tmp_result) {
        *test_result = true;
        FTS_TEST_SAVE_INFO("------ Initial Rawdata test PASS\n");
    } else {
        *test_result = false;
        FTS_TEST_SAVE_ERR("------ Initial Rawdata test NG\n");
        FTS_TEST_DBG("------ Initial Rawdata test NG");
    }

    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int ft5883_noise_test(struct fts_test *tdata, bool *test_result)
{
    int ret = 0;
    bool tmp_result = false;
    int i = 0;
    u8 fre = 0;
    u8 reg1a_val = 0;
    u8 reg1b_val = 0;
    u8 touch_value = 0;
    u8 data_sel = 0;
    u8 frame_h_byte = 0;
    u8 frame_l_byte = 0;
    int *noise = NULL;
    int test_count = 0;
    int csv_item_cnt = tdata->csv_item_cnt;
    struct mc_sc_threshold *thr = &tdata->ic.mc_sc.thr;
    struct item_error_result *error_result = &tdata->noise_error_result;

    FTS_TEST_FUNC_ENTER();
    FTS_TEST_SAVE_INFO("\n============ Test Item: Noise Test\n");
    noise = tdata->item6_data;

    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        if (!noise || !thr->noise_min || !thr->noise_max) {
            FTS_TEST_SAVE_ERR("noise/noise_min/noise_max is null\n");
            ret = -EINVAL;
            goto test_err;
        }

        tdata->csv_item_cnt = csv_item_cnt;
        tdata->csv_item_cnt++;
        tmp_result = false;
        memset(noise, 0, tdata->node.node_num * sizeof(int));
        ret = enter_factory_mode();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("failed to enter factory mode,ret=%d\n", ret);
            goto test_err;
        }

        /* panel differ test in mapping mode */
        ret = mapping_switch(MAPPING);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("switch mapping fail,ret=%d\n", ret);
            goto test_err;
        }

        /* save origin value */
        if ( test_count == 0) {
            ret = fts_test_read_reg(0x0D, &touch_value);
            if (ret < 0) {
                FTS_TEST_SAVE_ERR("read touch_value fail,ret=%d\n", ret);
                goto test_err;
            }

            FTS_TEST_INFO("noise(touch) value:%d", touch_value);
            for (i = 0; i < tdata->node.node_num; i++) {
                thr->noise_max[i] = touch_value * 4 * thr->noise_max[i] / 100;
            }
        }

        ret = fts_test_read_reg(FACTORY_REG_FRE_LIST, &fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read 0x0A fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(FACTORY_REG_DATA_SELECT, &data_sel);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read 0x06 fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(0x1A, &reg1a_val);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read reg1a fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(0x1B, &reg1b_val);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read reg1b fail,ret=%d\n", ret);
            goto test_err;
        }
        FTS_TEST_INFO("fre:%d,data_sel:%d,reg1a:%d,reg1b:%d", fre, data_sel, reg1a_val, reg1b_val);


        ret = fts_test_write_reg(FACTORY_REG_DATA_SELECT, 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set data_sel fail,ret=%d\n", ret);
            goto restore_reg;
        }
        sys_delay(10);

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
        }

        ret = fts_test_write_reg(0x1A, 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set reg1A fail,ret=%d\n", ret);
            goto restore_reg;
        }

        frame_h_byte = BYTE_OFF_8(thr->basic.noise_framenum);
        frame_l_byte = BYTE_OFF_0(thr->basic.noise_framenum);
        FTS_TEST_INFO("noise frame num:%d,%d", frame_h_byte, frame_l_byte);
        ret = fts_test_write_reg(0x1c, frame_h_byte);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("write 0x1c fail,ret=%d\n", ret);
            goto restore_reg;
        }

        ret = fts_test_write_reg(0x1d, frame_l_byte);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("write 0x1d fail,ret=%d\n", ret);
            goto restore_reg;
        }

        ret = fts_test_write_reg(0x1B, 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set reg1B fail,ret=%d\n", ret);
            goto restore_reg;
        }
        sys_delay(20);

        for (i = 0; i < 3; i++) {
            ret = get_noise_ft5883(tdata, &noise[0], 0x00, 0x01, false);
            if (ret < 0) {
                FTS_TEST_SAVE_ERR("get noise fails,ret=%d\n", ret);
                goto restore_reg;
            }
        }

        /* show test data */
        show_data(noise, false);

        /* compare */
        tmp_result = compare_array_new(error_result, noise, thr->noise_min, thr->noise_max, false);

        fts_ftest->result_noise_max = 0;
        fts_ftest->result_noise_min = 0xffff;
        for (i = 0; i < tdata->node.node_num; i++) {
            if (fts_ftest->result_noise_max < noise[i])
                fts_ftest->result_noise_max = noise[i];

            if (fts_ftest->result_noise_min > noise[i])
                fts_ftest->result_noise_min = noise[i];
        }

        get_null_noise(tdata);

restore_reg:
        /* set the origin value */
        ret = fts_test_write_reg(0x1A, reg1a_val);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore reg1a fail,ret=%d\n", ret);
        }

        ret = fts_test_write_reg(0x1B, reg1b_val);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore reg1b fail,ret=%d\n", ret);
        }

        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore 0x0A fail,ret=%d\n", ret);
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
        }

        ret = fts_test_write_reg(FACTORY_REG_DATA_SELECT, data_sel);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore data_sel fail,ret=%d\n", ret);
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
        }

test_err:
        if (ret < 0) {
            fts_reset_proc_for_test(200);
            continue;
        } else  if (tmp_result)
            break;

    }
    /* result */
    if (tmp_result) {
        *test_result = true;
        FTS_TEST_SAVE_INFO("------ noise test PASS\n");
    } else {
        *test_result = false;
        FTS_TEST_SAVE_ERR("------ noise test NG\n");
    }

    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int ft5883_check_reset(void)
{
    int i = 0;
    int ret = 0;
    u8 value = 0;

    ret = fts_reset_proc_for_test(50);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("reset fail,ret=%d\n", ret);
        return -EIO;
    }

    for (i = 0; i < 3; i++) {
        ret = fts_test_read_reg(0x9f, &value);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read reg9f fail,ret=%d\n", ret);
        }
        FTS_TEST_INFO("read reg9f=%x", value);
        if (value == 0x83) {
            return 0;
        }
        msleep(50);
    }
    return -EIO;
}

static bool ft5883_ex_rst_test(void)
{
    u8 value_1 = 0;
    u8 value_2 = 0;
    u8 value_3 = 0;
    int ret = 0;
    bool tmp_result = false;
    int test_count = 0;

    FTS_TEST_SAVE_INFO("\n============ Test Item: RST Test\n");
    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        tmp_result = false;
        ret = ft5883_check_reset();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("check reset failed,ret=%d\n", ret);
            goto out;
        }

        ret = fts_test_read_reg(0xad, &value_1);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("value_1 read reg 0xad fail,ret=%d\n", ret);
            goto out;
        }

        ret = fts_test_write_reg(0xad, (value_1 + 1));
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("write reg 0xad fail,ret=%d\n", ret);
            goto restore_reg;
        }

        msleep(10);
        ret = fts_test_read_reg(0xad, &value_2);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("value_2 read reg 0xad fail,ret=%d\n", ret);
            goto restore_reg;
        }

        FTS_TEST_INFO("value_1=%x,value_2=%x\n", value_1, value_2);
        if (value_2 != (value_1 + 1)) {
            FTS_TEST_SAVE_ERR("regad: read(%d)!=write(%d)", value_2, (value_1 + 1));
            goto restore_reg;
        }

        ret = ft5883_check_reset();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("check reset failed,ret=%d\n", ret);
            goto restore_reg;
        }

        ret = fts_test_read_reg(0xad, &value_3);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("after read reg 0xad fail,ret=%d\n", ret);
            goto restore_reg;
        }

        FTS_TEST_INFO("value_1=%x,value_3=%x\n", value_1, value_3);
        if (value_1 == value_3) {
            tmp_result = true;
        } else {
            tmp_result = false;
            FTS_TEST_SAVE_ERR("value_befor=%x,value_after=%x\n", value_1, value_3);
        }
restore_reg:
        fts_test_write_reg(0xad, value_1);
out:
        if (!tmp_result) {
            fts_reset_proc_for_test(200);
            continue;
        } else {
            break;
        }
    }
    return !!tmp_result;
}

static int ft5883_rst_test(struct fts_test *tdata, bool *test_result)
{
    bool tmp_result1 = false;

    tmp_result1 = ft5883_ex_rst_test();

    if (tmp_result1) {
        *test_result = true;
        FTS_TEST_SAVE_INFO("------ RST test PASS\n");
    } else {
        *test_result = false;
        FTS_TEST_SAVE_ERR("------ RST test NG\n");
    }

    return 0;
}

static int ft5883_auxiliary_freq_noise_test(struct fts_test *tdata, bool *test_result)
{
    int ret = 0;
    bool tmp_result[6] = {false, false, false, false, false, false,};
    int i = 0;
    int j = 0;
    u8 fre = 0;
    u8 reg1a_val = 0;
    u8 reg1b_val = 0;
    u8 touch_value = 0;
    u8 data_sel = 0;
    u8 frame_h_byte = 0;
    u8 frame_l_byte = 0;
    u8 scan_freq = 0;
    //int auxiliary_freq_noise_min = 0;
    int auxiliary_freq_noise_max = 0;
    int *noise = NULL;
    int *temp_noise = NULL;
    int test_count = 0;
    int csv_item_cnt = tdata->csv_item_cnt;
    struct mc_sc_threshold *thr = &tdata->ic.mc_sc.thr;
    u8 scan_mode = thr->basic.auxiliary_fre_noise_scan_mode;

    FTS_TEST_FUNC_ENTER();
    FTS_TEST_SAVE_INFO("\n============ Test Item: Auxiliary Freq Noise Test\n");
    noise = tdata->item7_data;


    if (!noise ) {
        FTS_TEST_SAVE_ERR("noise is null\n");
        ret = -EINVAL;
        goto test_err;
    }

    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        tdata->csv_item_cnt = csv_item_cnt;
        tdata->csv_item_cnt++;
        tmp_result[0] = false;
        tmp_result[1] = false;
        tmp_result[2] = false;
        tmp_result[3] = false;
        tmp_result[4] = false;
        tmp_result[5] = false;
        memset(noise, 0, tdata->node.node_num * sizeof(int) * 6);

        ret = enter_factory_mode();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("failed to enter factory mode,ret=%d\n", ret);
            goto test_err;
        }

        /* panel differ test in mapping mode */
        ret = mapping_switch(MAPPING);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("switch mapping fail,ret=%d\n", ret);
            goto test_err;
        }

        /* save origin value */
        ret = fts_test_read_reg(0x0D, &touch_value);
        if (ret) {
            FTS_TEST_SAVE_ERR("read touch_value fail,ret=%d\n", ret);
            goto test_err;
        }

        FTS_TEST_INFO("noise(touch) value:%d", touch_value);

        ret = fts_test_read_reg(FACTORY_REG_FRE_LIST, &fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read 0x0A fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(FACTORY_REG_DATA_SELECT, &data_sel);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read 0x06 fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(0x1A, &reg1a_val);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read reg1a fail,ret=%d\n", ret);
            goto test_err;
        }

        ret = fts_test_read_reg(0x1B, &reg1b_val);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read reg1b fail,ret=%d\n", ret);
            goto test_err;
        }
        FTS_TEST_INFO("fre:%d,data_sel:%d,reg1a:%d,reg1b:%d", fre, data_sel, reg1a_val, reg1b_val);


        ret = fts_test_write_reg(FACTORY_REG_DATA_SELECT, 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set data_sel fail,ret=%d\n", ret);
            goto restore_reg;
        }
        sys_delay(FACTORY_TEST_DELAY);

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update fail\n");
            goto restore_reg;
        }

        ret = fts_test_write_reg(0x1A, 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set reg1A fail,ret=%d\n", ret);
            goto restore_reg;
        }

        frame_h_byte = BYTE_OFF_8(thr->basic.auxiliary_fre_noise_framenum);
        frame_l_byte = BYTE_OFF_0(thr->basic.auxiliary_fre_noise_framenum);
        FTS_TEST_INFO("noise frame num:%d,%d", frame_h_byte, frame_l_byte);
        ret = fts_test_write_reg(0x1c, frame_h_byte);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("write 0x1c fail,ret=%d\n", ret);
            goto restore_reg;
        }

        ret = fts_test_write_reg(0x1d, frame_l_byte);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("write 0x1d fail,ret=%d\n", ret);
            goto restore_reg;
        }

        tdata->csv_item_af_noise = 0;
        for (i = 0; i < 6; i++) {
            tmp_result[i] = true;
            switch (i) {
            case 0:
                if (thr->basic.auxiliary_fre_noise_test_fre0) {
                    FTS_TEST_INFO("switch to freq %d to test noise", i);
                    scan_freq = 0;
                    temp_noise = noise + tdata->node.node_num * i;
                    tdata->csv_item_af_noise |= (1 << i);
                    auxiliary_freq_noise_max =
                        touch_value * thr->basic.auxiliary_fre_noise_test_fre0_threshold;
                } else {
                    continue;
                }
                break;
            case 1:
                if (thr->basic.auxiliary_fre_noise_test_fre1) {
                    FTS_TEST_INFO("switch to freq %d to test noise", i);
                    scan_freq = 1;
                    temp_noise = noise + tdata->node.node_num * i;
                    tdata->csv_item_af_noise |= (1 << i);
                    auxiliary_freq_noise_max =
                        touch_value * 4 * thr->basic.auxiliary_fre_noise_test_fre1_threshold / 100;

                } else {
                    continue;
                }
                break;
            case 2:
                if (thr->basic.auxiliary_fre_noise_test_fre2) {
                    FTS_TEST_INFO("switch to freq %d to test noise", i);
                    scan_freq = 2;
                    temp_noise = noise + tdata->node.node_num * i;
                    tdata->csv_item_af_noise |= (1 << i);
                    auxiliary_freq_noise_max =
                        touch_value * 4 * thr->basic.auxiliary_fre_noise_test_fre2_threshold / 100;
                } else {
                    continue;
                }
                break;
            case 3:
                if (thr->basic.auxiliary_fre_noise_test_fre3) {
                    FTS_TEST_INFO("switch to freq %d to test noise", i);
                    scan_freq = 3;
                    temp_noise = noise + tdata->node.node_num * i;
                    tdata->csv_item_af_noise |= (1 << i);
                    auxiliary_freq_noise_max =
                        touch_value * 4 * thr->basic.auxiliary_fre_noise_test_fre3_threshold / 100;
                } else {
                    continue;
                }
                break;
            case 4:
                if (thr->basic.auxiliary_fre_noise_test_fre4) {
                    FTS_TEST_INFO("switch to freq %d to test noise", i);
                    scan_freq = 4;
                    temp_noise = noise + tdata->node.node_num * i;
                    tdata->csv_item_af_noise |= (1 << i);
                    auxiliary_freq_noise_max =
                        touch_value * 4 * thr->basic.auxiliary_fre_noise_test_fre4_threshold / 100;
                } else {
                    continue;
                }
                break;
            case 5:
                if (thr->basic.auxiliary_fre_noise_test_fre5) {
                    FTS_TEST_INFO("switch to freq %d to test noise", i);
                    scan_freq = 5;
                    temp_noise = noise + tdata->node.node_num * i;
                    tdata->csv_item_af_noise |= (1 << i);
                    auxiliary_freq_noise_max =
                        touch_value * 4 * thr->basic.auxiliary_fre_noise_test_fre5_threshold / 100;
                } else {
                    continue;
                }
                break;
            }

            ret = get_noise_ft5883(tdata, temp_noise, scan_freq, scan_mode, false);
            if (ret < 0) {
                FTS_TEST_SAVE_ERR("get noise fails,ret=%d\n", ret);
                goto restore_reg;
            }

            /* show test data */
            show_data(temp_noise, false);

            /* compare */
            tmp_result[i] = compare_data_new(&tdata->af_noise_error_result[i], temp_noise, 0, auxiliary_freq_noise_max, 0, 0,
                                             false);

            fts_ftest->result_af_noise_max[i] = 0;
            fts_ftest->result_af_noise_min[i] = 0xffff;
            for (j = 0; j < tdata->node.node_num; j++) {
                if (fts_ftest->result_af_noise_max[i] < temp_noise[j])
                    fts_ftest->result_af_noise_max[i] = temp_noise[j];

                if (fts_ftest->result_af_noise_min[i] > temp_noise[j])
                    fts_ftest->result_af_noise_min[i] = temp_noise[j];
            }
        }


restore_reg:
        /* set the origin value */
        ret = fts_test_write_reg(0x1A, reg1a_val);
        if (ret) {
            FTS_TEST_SAVE_ERR("restore reg1a fail,ret=%d\n", ret);
        }

        ret = fts_test_write_reg(0x1B, reg1b_val);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore reg1b fail,ret=%d\n", ret);
        }

        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, fre);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore 0x0A fail,ret=%d\n", ret);
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update 0 fail\n");
        }

        ret = fts_test_write_reg(FACTORY_REG_DATA_SELECT, data_sel);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("restore data_sel fail,ret=%d\n", ret);
        }

        ret = wait_state_update(TEST_RETVAL_AA);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("wait state update 1 fail\n");
        }

test_err:
        if (ret < 0) {
            fts_reset_proc_for_test(200);
            continue;
        } else if (tmp_result[0] && tmp_result[1] && tmp_result[2] && tmp_result[3] && tmp_result[4] && tmp_result[5])
            break;

    }
    /* result */
    if (tmp_result[0] && tmp_result[1] && tmp_result[2] && tmp_result[3] && tmp_result[4] && tmp_result[5]) {
        *test_result = true;
        FTS_TEST_SAVE_INFO("------ Auxiliary Freq noise test PASS\n");
    } else {
        *test_result = false;
        FTS_TEST_SAVE_ERR("------ Auxiliary Freq noise test NG\n");
    }

    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int get_rawshift_fre_data(struct fts_test *tdata, int *data, uint8_t fre, int frame_num, bool *test_result)
{
    int ret = 0;
    int i = 0;
    int j = 0;
    bool result = false;
    int get_fre_data_cnt = 0;
    int *temp_rawdata = NULL;

    if (!data) {
        FTS_TEST_SAVE_ERR("data is null\n");
        ret = -EINVAL;
        goto test_err;
    }

    temp_rawdata = fts_malloc(tdata->node.node_num * sizeof(int));
    if (!temp_rawdata) {
        FTS_TEST_SAVE_ERR("memory temp_rawdata malloc fails");
        goto test_err;
    }

    result = true;

    ret = fts_test_write_reg(0x0a, fre);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("set fre%d fail,ret=%d\n", fre, ret);
        goto test_err;
    }
    sys_delay(FACTORY_TEST_DELAY);
    /* wait fw state update */
    ret = wait_state_update(TEST_RETVAL_AA);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("wait state update fail\n");
        goto test_err;
    }

    ret = start_scan();
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("scan fail\n");
        goto test_err;
    }
    for (i = 0; i < 3; i++) {
        /* lost 3 frames, in order to obtain stable data */
        ret = get_rawdata(temp_rawdata);
    }

    get_fre_data_cnt = 0;
    /*********************GET RAWDATA*********************/
    for (i = 0; i < frame_num; i++) {
        ret = get_rawdata(temp_rawdata);
        if (ret == 0) {
            for (j = 0; j < tdata->node.node_num; j++) {
                data[j] += temp_rawdata[j];
            }
            get_fre_data_cnt++;
        }
    }

    if (get_fre_data_cnt) {
        for (j = 0; j < tdata->node.node_num; j++) {
            data[j] /= get_fre_data_cnt;
        }
    } else {
        result = false;
    }

test_err:
    if (temp_rawdata) {
        fts_free(temp_rawdata);
    }

    *test_result = result;

    return ret;

}

static int ft5883_rawshift_fre_test(struct fts_test *tdata, bool *test_result)
{
    int ret = 0;
    int i = 0;
    int j = 0;
    bool tmp_result = false;
    bool result[6] = {false};
    struct mc_sc_threshold *thr = &fts_ftest->ic.mc_sc.thr;
    int *rawshift_fre_data = NULL;
    int *rawdata_avg_freq = NULL;
    int *rawdata_avg_min = NULL;
    int *rawdata_avg_max = NULL;
    int *rawdata_avg_max_min = NULL;
    int frame_num = thr->basic.rawshift_fre_frames;
    int fre_cnt = 0;
    int test_count = 0;
    int csv_item_cnt = tdata->csv_item_cnt;

    FTS_TEST_SAVE_INFO("\n============ Test Item: RawShift Fre Test\n");
    rawshift_fre_data = tdata->item8_data;

    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        if (!rawshift_fre_data || !thr->basic.rawshift_fre || !thr->basic.rawshift_fre_threshold) {
            FTS_TEST_SAVE_ERR("rawshift_fre_data/rawshift_fre/rawshift_fre_threshold is null\n");
            ret = -EINVAL;
            goto test_err;
        }

        result[0] = false;
        result[1] = false;
        result[2] = false;
        result[3] = false;
        result[4] = false;
        result[5] = false;
        tmp_result = false;
        csv_item_cnt = tdata->csv_item_cnt;
        tdata->csv_item_cnt++;
        memset(rawshift_fre_data, 0, tdata->node.node_num * sizeof(int) * 9);
        ret = enter_factory_mode();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("failed to enter factory mode,ret=%d\n", ret);
            goto test_err;
        }

        /***********************TODO : 背景颜色选择全白画面********************/
        fre_cnt = 0;
        rawdata_avg_max = rawshift_fre_data + tdata->node.node_num * 6;
        rawdata_avg_min = rawshift_fre_data + tdata->node.node_num * 7;
        rawdata_avg_max_min = rawshift_fre_data + tdata->node.node_num * 8;
        for (j = 0; j < tdata->node.node_num; j++) {
            rawdata_avg_max[j] = 0;
            rawdata_avg_min[j] = 0xffff;
        }
        fts_ftest->result_srawfreq_avg_max = 0;
        fts_ftest->result_srawfreq_avg_min = 0xffff;
        fts_ftest->result_srawfreq_max_max = 0;
        fts_ftest->result_srawfreq_max_min = 0xffff;
        fts_ftest->result_srawfreq_min_max = 0;
        fts_ftest->result_srawfreq_min_min = 0xffff;

        for ( i = 0; i < 6; i++ ) {
            fts_ftest->result_srawfreq_max[i] = 0;
            fts_ftest->result_srawfreq_min[i] = 0xffff;
            result[i] = true;
            switch (i) {
            case 0:
                if (!thr->basic.rawshift_fre_fre0) {
                    continue;
                }
                break;

            case 1:
                if (!thr->basic.rawshift_fre_fre1) {
                    continue;
                }
                break;

            case 2:
                if (!thr->basic.rawshift_fre_fre2) {
                    continue;
                }
                break;

            case 3:
                if (!thr->basic.rawshift_fre_fre3) {
                    continue;
                }
                break;

            case 4:
                if (!thr->basic.rawshift_fre_fre4) {
                    continue;
                }
                break;

            case 5:
                if (!thr->basic.rawshift_fre_fre5) {
                    continue;
                }
                break;
            }

            FTS_TEST_INFO("switch to freq %d to test rawshift", i);

            rawdata_avg_freq = rawshift_fre_data + fre_cnt;
            ret = get_rawshift_fre_data(tdata, rawdata_avg_freq, i, frame_num, &result[i]);
            if (ret < 0) {
                result[i] = false;
                goto test_err;
            }
            for (j = 0; j < tdata->node.node_num; j++) {
                if (fts_ftest->result_srawfreq_max_max < rawdata_avg_freq[j])
                    fts_ftest->result_srawfreq_max_max = rawdata_avg_freq[j];
                if (fts_ftest->result_srawfreq_max_min > rawdata_avg_freq[j])
                    fts_ftest->result_srawfreq_max_min = rawdata_avg_freq[j];

                if (fts_ftest->result_srawfreq_min_max < rawdata_avg_freq[j])
                    fts_ftest->result_srawfreq_min_max = rawdata_avg_freq[j];
                if (fts_ftest->result_srawfreq_min_min > rawdata_avg_freq[j])
                    fts_ftest->result_srawfreq_min_min = rawdata_avg_freq[j];

                if (fts_ftest->result_srawfreq_max[i] < rawdata_avg_freq[j])
                    fts_ftest->result_srawfreq_max[i] = rawdata_avg_freq[j];
                if (fts_ftest->result_srawfreq_min[i] > rawdata_avg_freq[j])
                    fts_ftest->result_srawfreq_min[i] = rawdata_avg_freq[j];

                if (rawdata_avg_min[j] > rawdata_avg_freq[j])
                    rawdata_avg_min[j] = rawdata_avg_freq[j];

                if (rawdata_avg_max[j] < rawdata_avg_freq[j])
                    rawdata_avg_max[j] = rawdata_avg_freq[j];
            }
            tdata->csv_item_srawfre |= (1 << i);
            fre_cnt += tdata->node.node_num;
        }


        if (tdata->csv_item_srawfre) {
            tdata->csv_item_srawfre |= 0x40 | 0x80 | 0x100;
            tmp_result = true;
            for (i = 0; i <  tdata->node.node_num; i++) {
                rawdata_avg_max_min[i] = abs(rawdata_avg_max[i] - rawdata_avg_min[i]);
            }

            /* show test data */
            show_data(rawdata_avg_max_min, false);
            /* compare */
            tmp_result = compare_data_new(&tdata->rawshift_freq_error_result, rawdata_avg_max_min, 0,
                                          thr->basic.rawshift_fre_threshold, 0, 0, false);
            for (j = 0; j < tdata->node.node_num; j++) {
                if (fts_ftest->result_srawfreq_avg_max < rawdata_avg_max_min[j])
                    fts_ftest->result_srawfreq_avg_max = rawdata_avg_max_min[j];
                if (fts_ftest->result_srawfreq_avg_min > rawdata_avg_max_min[j])
                    fts_ftest->result_srawfreq_avg_min = rawdata_avg_max_min[j];
            }
        }

test_err:
        if (ret < 0) {
            fts_reset_proc_for_test(200);
            continue;
        } else if (tmp_result && result[0] && result[1] && result[2] && result[3] && result[4] && result[5])
            break;
    }

    if (tmp_result && result[0] && result[1] && result[2] && result[3] && result[4] && result[5]) {
        *test_result = true;
        FTS_TEST_SAVE_INFO("rawshift fre test is OK\n");
    } else {
        *test_result = false;
        FTS_TEST_SAVE_ERR("rawshift fre test is NG\n");
    }

    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int ft5883_rawshift_pic_test(struct fts_test *tdata, bool *test_result, int type)
{
    int ret = 0;
    int i = 0;
    bool result0 = false;
    bool result1 = false;
    bool result2 = false;
    struct mc_sc_threshold *thr = &fts_ftest->ic.mc_sc.thr;
    //int *rawshift_pic_data = NULL;
    int *rawdata_avg_black = tdata->raws_data_pic[1];
    int *rawdata_avg_white = tdata->raws_data_pic[0];
    int *rawdata_avg_wb = tdata->raws_data_pic[2];
    int frame_num = thr->basic.rawshift_pic_frames;
    int test_count = 0;
    int csv_item_cnt = tdata->csv_item_cnt;

    FTS_TEST_SAVE_INFO("\n============ Test Item: RawShift PIC Test\n");
    // rawshift_pic_data = tdata->item9_data;


    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        result0 = false;
        result1 = false;
        result2 = false;
        tdata->csv_item_cnt = csv_item_cnt;
        tdata->csv_item_cnt++;
        if (!thr->basic.rawshift_pic || !thr->basic.rawshift_pic_threshold) {
            FTS_TEST_SAVE_ERR("rawshift_pic_data/rawshift_pic/rawshift_pic_threshold is null\n");
            ret = -EINVAL;
            goto test_err;
        }

        ret = enter_factory_mode();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("failed to enter factory mode,ret=%d\n", ret);
            goto test_err;
        }
        if (type == 0) {
            result0 = true;
            tdata->csv_item_srawpic = 0;
            /*************** TODO: 背景设置为纯黑色*********/
            // rawdata_avg_black = rawshift_pic_data;
            ret = get_rawshift_fre_data(tdata, rawdata_avg_black, 0x81, frame_num, &result0);
            if (ret < 0) {
                result0 = false;
                goto test_err;
            }
            tdata->csv_item_srawpic |= 0x01;
            /* show test data */
            show_data(rawdata_avg_black, false);
        } else if (type == 1) {
            /*************** TODO: 背景设置为纯白色*********/
            result1 = true;
            // rawdata_avg_white = rawshift_pic_data + tdata->node.node_num;
            ret = get_rawshift_fre_data(tdata, rawdata_avg_white, 0x81, frame_num, &result1);
            if (ret < 0) {
                result1 = false;
                goto test_err;
            }
            tdata->csv_item_srawpic |= 0x02;
            /* show test data */
            show_data(rawdata_avg_white, false);
        }

        if (tdata->csv_item_srawpic == 0x03) {
            result2 = true;
            tdata->csv_item_srawpic |= 0x04;
            //rawdata_avg_wb = rawshift_pic_data + tdata->node.node_num * 2;
            for (i = 0; i < tdata->node.node_num; i++) {
                rawdata_avg_wb[i] = abs(rawdata_avg_black[i] - rawdata_avg_white[i]);
            }

            /* show test data */
            show_data(rawdata_avg_wb, false);

            /* compare */
            result2 = compare_data_new(&tdata->rawshift_pic_error_result, rawdata_avg_wb, 0, thr->basic.rawshift_pic_threshold, 0,
                                       0, false);
            fts_ftest->result_srawpic_wb_max = 0;
            fts_ftest->result_srawpic_black_max = 0;
            fts_ftest->result_srawpic_white_max = 0;
            fts_ftest->result_srawpic_wb_min = 0xffff;
            fts_ftest->result_srawpic_black_min = 0xffff;
            fts_ftest->result_srawpic_white_min = 0xffff;
            for (i = 0; i < tdata->node.node_num; i++) {
                if (fts_ftest->result_srawpic_wb_max < rawdata_avg_wb[i])
                    fts_ftest->result_srawpic_wb_max = rawdata_avg_wb[i];
                if (fts_ftest->result_srawpic_black_max < rawdata_avg_black[i])
                    fts_ftest->result_srawpic_black_max = rawdata_avg_black[i];
                if (fts_ftest->result_srawpic_white_max < rawdata_avg_white[i])
                    fts_ftest->result_srawpic_white_max = rawdata_avg_white[i];

                if (fts_ftest->result_srawpic_wb_min > rawdata_avg_wb[i])
                    fts_ftest->result_srawpic_wb_min = rawdata_avg_wb[i];
                if (fts_ftest->result_srawpic_black_min > rawdata_avg_black[i])
                    fts_ftest->result_srawpic_black_min = rawdata_avg_black[i];
                if (fts_ftest->result_srawpic_white_min > rawdata_avg_white[i])
                    fts_ftest->result_srawpic_white_min = rawdata_avg_white[i];
            }
        }


test_err:
        if (ret < 0) {
            fts_reset_proc_for_test(200);
            continue;
        } else if (((tdata->csv_item_srawpic & 0x04)&&result2) || ((type == 0) && result0) || ((type == 1) && result0))
            break;
    }

    if (tdata->csv_item_srawpic & 0x04) {
        if (result2) {
            FTS_TEST_SAVE_INFO("rawshift pic is OK\n");
            *test_result = true;
        } else {
            FTS_TEST_SAVE_INFO("rawshift pic is NG\n");
            *test_result = false;
        }
    } else {
        if (type == 0) {
            if (result0) {
                FTS_TEST_SAVE_INFO("rawshift pic block is OK\n");
                *test_result = true;
            } else {
                FTS_TEST_SAVE_INFO("rawshift pic block is NG\n");
                *test_result = false;
            }
        } else if (type == 1) {
            if (result0) {
                FTS_TEST_SAVE_INFO("rawshift pic white is OK\n");
                *test_result = true;
            } else {
                FTS_TEST_SAVE_INFO("rawshift pic white is NG\n");
                *test_result = false;
            }
        }
    }

    return ret;
}

static int fts_rawshift_fre_test(void)
{
    int ret = 0;
    bool tmp_result = false;
    struct fts_test *tdata = fts_ftest;
    struct mc_sc_testitem *test_item = &tdata->ic.mc_sc.u.item;

    tdata->item8_data = fts_malloc(tdata->node.node_num * sizeof(int) * 9);
    if (!tdata->item8_data) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    if (true == test_item->rawshift_test) {
        ret = ft5883_rawshift_fre_test(tdata, &tmp_result);
        if ((ret < 0) || (false == tmp_result)) {
            return false;
        }
    }

    return tmp_result;
}

static int fts_rawshift_pic_black_test(void)
{
    int ret = 0;
    bool tmp_result = false;
    struct fts_test *tdata = fts_ftest;
    struct mc_sc_testitem *test_item = &tdata->ic.mc_sc.u.item;


    if (true == test_item->rawshift_test) {
        ret = ft5883_rawshift_pic_test(tdata, &tmp_result, 0);
        if ((ret < 0) || (false == tmp_result)) {
            return false;
        }
    }

    return tmp_result;
}

static int fts_rawshift_pic_white_test(void)
{
    int ret = 0;
    bool tmp_result = false;
    struct fts_test *tdata = fts_ftest;
    struct mc_sc_testitem *test_item = &tdata->ic.mc_sc.u.item;

    if (true == test_item->rawshift_test) {
        ret = ft5883_rawshift_pic_test(tdata, &tmp_result, 1);
        if ((ret < 0) || (false == tmp_result)) {
            return false;
        }
    }

    return tmp_result;
}

static int malloc_item_data(struct fts_test *tdata)
{
    tdata->item1_data = fts_malloc(tdata->node.node_num * sizeof(int));
    if (!tdata->item1_data) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    tdata->item2_data = fts_malloc(tdata->node.node_num * sizeof(int) * 2);
    if (!tdata->item2_data) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    tdata->item3_data = fts_malloc((tdata->sc_node.node_num + tdata->sc_node.rx_num + 1) * sizeof(int) * 10);
    if (!tdata->item3_data) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    tdata->item4_data = fts_malloc((tdata->sc_node.node_num + tdata->sc_node.rx_num + 1) * sizeof(int) * 5);
    if (!tdata->item4_data) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    tdata->item5_data = fts_malloc(tdata->node.node_num * sizeof(int));
    if (!tdata->item5_data) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    tdata->item6_data = fts_malloc(tdata->node.node_num * sizeof(int));
    if (!tdata->item6_data) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    tdata->item7_data = fts_malloc(tdata->node.node_num * sizeof(int) * 6);
    if (!tdata->item7_data) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    tdata->item10_data = fts_malloc(tdata->node.node_num * sizeof(int) * 15);
    if (!tdata->item10_data) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }


    return 0;
}

static void free_item_data(struct fts_test *tdata)
{
    fts_free(tdata->item1_data);
    fts_free(tdata->item2_data);
    fts_free(tdata->item3_data);
    fts_free(tdata->item4_data);
    fts_free(tdata->item5_data);
    fts_free(tdata->item6_data);
    fts_free(tdata->item7_data);
    fts_free(tdata->item8_data);
    //fts_free(tdata->item9_data);
    fts_free(tdata->item10_data);
}

static int start_test_ft5883(void)
{
    int ret = 0;
    struct fts_test *tdata = fts_ftest;
    struct mc_sc_testitem *test_item = &tdata->ic.mc_sc.u.item;
    bool temp_result = false;
    bool test_result = true;

    FTS_TEST_FUNC_ENTER();
    FTS_TEST_INFO("test item:0x%x", tdata->ic.mc_sc.u.tmp);

    tdata->itemresult = RESULT_NONE;
    ret = fts_test_read_reg(0x14, &tdata->fre_num);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("read fre_num fails");
        return ret;
    }
    FTS_TEST_INFO("fre_num:%d", tdata->fre_num);

    ret = malloc_item_data(tdata);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    /* rawdata test */
    if (true == test_item->rawdata_test) {
        ret = ft5883_rawdata_test(tdata, &temp_result);
        if ((ret < 0) || (false == temp_result)) {
            tdata->itemresult |= RAWDATA_TEST_RESULT;
        }
    }

    if (true == test_item->rawdata_uniformity_test) {
        ret = ft5883_uniformity_test(tdata, &temp_result);
        if ((ret < 0) || (false == temp_result)) {
            tdata->itemresult |= UNIFORMITY_TEST_RESULT;
        }
    }

    /* scap_cb test */
    if (true == test_item->scap_cb_test) {
        ret = ft5883_scap_cb_test(tdata, &temp_result);
        if ((ret < 0) || (false == temp_result)) {
            tdata->itemresult |= CB_TEST_RESULT;
        }
    }

    /* scap_rawdata test */
    if (true == test_item->scap_rawdata_test) {
        ret = ft5883_scap_rawdata_test(tdata, &temp_result);
        if ((ret < 0) || (false == temp_result)) {
            tdata->itemresult |= SCAP_RAWDATA_TEST_RESULT;
        }
    }

    if (true == test_item->short_test) {
        ret = ft5883_short_test(tdata, &temp_result);
        if ((ret < 0) || (false == temp_result)) {
            tdata->itemresult |= SHORT_TEST_RESULT;
        }
    }

    /* initial rawdata test */
    if (true == test_item->initial_rawdata_test) {
        ret = ft5883_initial_rawdata_test(tdata, &temp_result);
        if ((ret < 0) || (false == temp_result)) {
            tdata->itemresult |= INITIAL_RAWDATA_TEST_RESULT;
        }
    }

    if (true == test_item->noise_test) {
        ret = ft5883_noise_test(tdata, &temp_result);
        if ((ret < 0) || (false == temp_result)) {
            tdata->itemresult |= NOISE_TEST_RESULT;
        }
    }

    if (true == test_item->auxiliary_freq_noise_test) {
        ret = ft5883_auxiliary_freq_noise_test(tdata, &temp_result);
        if ((ret < 0) || (false == temp_result)) {
            tdata->itemresult |= AF_NOISE_TEST_RESULT;
        }
    }

    if (true == test_item->reset_pin_test) {
        ret = ft5883_rst_test(tdata, &temp_result);
        if ((ret < 0) || (false == temp_result)) {
            tdata->itemresult |= RST_TEST_RESULT;
        }
    }

    /* restore mapping state */
    fts_test_write_reg(FACTORY_REG_NOMAPPING, tdata->mapping);

    FTS_TEST_INFO("============Test result: 0x%x", tdata->itemresult);
    if (tdata->itemresult)
        test_result = false;

    FTS_TEST_FUNC_EXIT();
    return test_result;
}

static int read_lockdown_info(u8 *lockdown_info, u8 offset)
{
    int ret = 0;
    int i = 0;
    u8 *val = lockdown_info;
    u8 reg70 = 0;

	if (!lockdown_info) {
		FTS_TEST_ERROR("lockdown_info is NULL!!!");
		return false;
	}

	enter_factory_mode();
	fts_test_write_reg(0x71, offset);
	fts_test_write_reg(0x72, 0x30);
	fts_test_write_reg(0x70, 0x01);
	for (i = 0; i < 3; i++) {
		msleep(100);
		fts_test_read_reg(0x70, &reg70);
		if (reg70 == 0xAA) {
			break;
		}

	}

	if (i >= 3) {
		return false;
	}
	ret = fts_test_read(0x73, val, 0x10);
	if (ret < 0) {
		FTS_TEST_ERROR("read lockdown info fail!!!");
		return false;
	}

    return true;
}
static int ft5883_read_lockdown(u8 *lockdown_info, u32 len)
{
    int i = 0;
    int j = 0;
    int m = 0;
    u8 val[64] = { 0 };
    bool result = false;
	int offset = 0;
	u8 info_offset[3] = {0x31, 0x35, 0x39};


    for (i = 0; i < 3; i++) {
        offset = 0;
	    for (j = 0; j < 3; j++) {
		   if (read_lockdown_info(&val[offset], info_offset[j])) {
				offset += 16;
		   } else {
				continue;
		   }
        }

        if (offset != 0x30) {
            FTS_TEST_ERROR("read lockdown info fail!!!");
            continue;
        } else {
            for (m = 0x30 - 1; m > 0; m--) {
                if (val[m] != 0xFF) {
                    break;
                }
            }
            for (j = 0; j < len; j++) {
                lockdown_info[j] = val[(m / 16) * 16 + j];
            }
            result = true;
            break;
        }
    }

    if (i >= 3) {
        result = false;
    }

    if (result == true) {
        FTS_TEST_SAVE_INFO("------ read lockdown PASS\n\n");
    } else {
        FTS_TEST_SAVE_ERR("------ read lockdown NG\n");
    }

    fts_test_write_command(0x08);
    msleep(200);
    enter_factory_mode();
    return 0;
}

static int fts_short_test(void)
{
    int ret = 0;
    struct fts_test *tdata = fts_ftest;
    struct mc_sc_testitem *test_item = &tdata->ic.mc_sc.u.item;
    bool temp_result = false;
    bool test_result = true;
    FTS_TEST_FUNC_ENTER();
    ret = fts_test_read_reg(0x14, &tdata->fre_num);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("read fre_num fails");
        return ret;
    }
    FTS_TEST_INFO("fre_num:%d", tdata->fre_num);

    ret = malloc_item_data(tdata);
    if (ret < 0) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }

    if (ret < 0) {
        FTS_TEST_SAVE_ERR("memory malloc fails");
        return -ENOMEM;
    }
    /* short test */
    if (true == test_item->short_test) {
        ret = ft5883_short_test(tdata, &temp_result);
        if ((ret < 0) || (false == temp_result))
            test_result = false;
    }

    if (test_result == true)
        ret = SELFTEST_PASS;
    else
        ret = SELFTEST_FAIL;
    fts_test_write_reg(FACTORY_REG_NOMAPPING, tdata->mapping);
    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int fts_spi_test(void)
{
    int ret = 0;
    struct fts_test *tdata = fts_ftest;
    /* struct mc_sc_testitem *test_item = &tdata->ic.mc_sc.u.item; */
    u8 chip_id[2] = { 0 };
    int cnt = 0;
    int test_count = 0;

    FTS_TEST_FUNC_ENTER();
    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        ret = fts_test_read_reg(0x14, &tdata->fre_num);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read fre_num fails");
            ret = -ENOMEM;
            goto test_err;
        }
        FTS_TEST_INFO("fre_num:%d", tdata->fre_num);

        ret = malloc_item_data(tdata);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("memory malloc fails");
            ret = -ENOMEM;
            goto test_err;
        }

        if (ret < 0) {
            FTS_TEST_SAVE_ERR("memory malloc fails");
            ret = -ENOMEM;
            goto  test_err;
        }
        do {
            ret = fts_read_reg(FTS_REG_CHIP_ID, &chip_id[0]);
            ret = fts_read_reg(FTS_REG_CHIP_ID2, &chip_id[1]);
            if ((ret < 0) || (chip_id[0] == 0x0) || (chip_id[1] == 0x0)) {
                if (ret < 0) {
                    ret = -ENOMEM;
                    break;
                }
                cnt++;
                ret = SELFTEST_FAIL;
                msleep(100);
            } else {
                ret = SELFTEST_PASS;
                FTS_TEST_INFO("spi test success, Device id: 0x%02x%02x",
                              chip_id[0], chip_id[1]);
                break;
            }
        } while (cnt < 10);

test_err:
        if (test_count >= (FTS_TEST_MAX - 1)) {
            ret = SELFTEST_FAIL;
            break;
        } else {
            if (ret < 0) {
                fts_reset_proc_for_test(200);
                continue;
            } else
                break;
        }

    }
    fts_test_write_reg(FACTORY_REG_NOMAPPING, tdata->mapping);
    FTS_TEST_FUNC_EXIT();
    return ret;
}

static int param_init_ft5883(void)
{
    struct mc_sc_threshold *thr = &fts_ftest->ic.mc_sc.thr;

    get_value_basic("SCapCbTest_SDT_Min", &thr->basic.scap_cb_sdt_min);
    get_value_basic("SCapCbTest_SDT_Max", &thr->basic.scap_cb_sdt_max);
    get_value_basic("ScapCBTest_SDT", &thr->basic.scap_cb_sdt_check);
    get_value_basic("SCapCbTest_HyBrid_Min", &thr->basic.scap_cb_hybrid_min);
    get_value_basic("SCapCbTest_HyBrid_Max", &thr->basic.scap_cb_hybrid_max);
    get_value_basic("ScapCBTest_SetHyBrid", &thr->basic.scap_cb_hybrid_check);
    get_value_basic("SCapCbTest_NormalDiff_Min", &thr->basic.scap_cb_normal_diff_min);
    get_value_basic("SCapCbTest_NormalDiff_Max", &thr->basic.scap_cb_normal_diff_max);
    get_value_basic("ScapCBTest_NormalDiff", &thr->basic.scap_cb_normal_diff_check);
    FTS_TEST_INFO("CB,On(%d,%d),Off(%d,%d),SDT(%d,%d),hybrid(%d,%d),Normal_diff(%d,%d)",
                  thr->basic.scap_cb_on_min, thr->basic.scap_cb_on_max,
                  thr->basic.scap_cb_off_min, thr->basic.scap_cb_off_max,
                  thr->basic.scap_cb_sdt_min, thr->basic.scap_cb_sdt_max,
                  thr->basic.scap_cb_hybrid_min, thr->basic.scap_cb_hybrid_max,
                  thr->basic.scap_cb_normal_diff_min, thr->basic.scap_cb_normal_diff_max);

    get_value_basic("SCapCbTest_ON_Global_Cb_Min", &thr->basic.scap_cb_on_gcb_min);
    get_value_basic("SCapCbTest_ON_Global_Cb_Max", &thr->basic.scap_cb_on_gcb_max);
    get_value_basic("SCapCbTest_OFF_Global_Cb_Min", &thr->basic.scap_cb_off_gcb_min);
    get_value_basic("SCapCbTest_OFF_Global_Cb_Max", &thr->basic.scap_cb_off_gcb_max);
    get_value_basic("SCapCbTest_SDT_Global_Cb_Min", &thr->basic.scap_cb_sdt_gcb_min);
    get_value_basic("SCapCbTest_SDT_Global_Cb_Max", &thr->basic.scap_cb_sdt_gcb_max);
    get_value_basic("SCapCbTest_HyBrid_Global_Cb_Min", &thr->basic.scap_cb_hybrid_gcb_min);
    get_value_basic("SCapCbTest_HyBrid_Global_Cb_Max", &thr->basic.scap_cb_hybrid_gcb_max);
    get_value_basic("SCapCbTest_NormalDiff_Global_Cb_Min", &thr->basic.scap_cb_normal_diff_gcb_min);
    get_value_basic("SCapCbTest_NormalDiff_Global_Cb_Max", &thr->basic.scap_cb_normal_diff_gcb_max);
    FTS_TEST_INFO("GCB,On(%d,%d),Off(%d,%d),SDT(%d,%d),hybrid(%d,%d),Normal_diff(%d,%d)",
                  thr->basic.scap_cb_on_gcb_min, thr->basic.scap_cb_on_gcb_max,
                  thr->basic.scap_cb_off_gcb_min, thr->basic.scap_cb_off_gcb_max,
                  thr->basic.scap_cb_sdt_gcb_min, thr->basic.scap_cb_sdt_gcb_max,
                  thr->basic.scap_cb_hybrid_gcb_min, thr->basic.scap_cb_hybrid_gcb_max,
                  thr->basic.scap_cb_normal_diff_gcb_min, thr->basic.scap_cb_normal_diff_gcb_max);

    get_value_basic("SCapCbTest_ON_Cf_Cb_Min", &thr->basic.scap_cb_on_cf_min);
    get_value_basic("SCapCbTest_ON_Cf_Cb_Max", &thr->basic.scap_cb_on_cf_max);
    get_value_basic("SCapCbTest_OFF_Cf_Cb_Min", &thr->basic.scap_cb_off_cf_min);
    get_value_basic("SCapCbTest_OFF_Cf_Cb_Max", &thr->basic.scap_cb_off_cf_max);
    get_value_basic("SCapCbTest_High_Cf_Cb_Min", &thr->basic.scap_cb_hi_cf_min);
    get_value_basic("SCapCbTest_High_Cf_Cb_Max", &thr->basic.scap_cb_hi_cf_max);

    get_value_basic("SCapRawDataTest_SDT_Min", &thr->basic.scap_rawdata_sdt_min);
    get_value_basic("SCapRawDataTest_SDT_Max", &thr->basic.scap_rawdata_sdt_max);
    get_value_basic("SCapRawDataTest_SetSDT", &thr->basic.scap_rawdata_sdt_check);
    get_value_basic("SCapRawDataTest_HyBrid_Min", &thr->basic.scap_rawdata_hybrid_min);
    get_value_basic("SCapRawDataTest_HyBrid_Max", &thr->basic.scap_rawdata_hybrid_max);
    get_value_basic("SCapRawDataTest_SetHyBrid", &thr->basic.scap_rawdata_hybrid_check);
    get_value_basic("SCapRawDataTest_NormalDiff_Min", &thr->basic.scap_rawdata_normal_diff_min);
    get_value_basic("SCapRawDataTest_NormalDiff_Max", &thr->basic.scap_rawdata_normal_diff_max);
    get_value_basic("SCapRawDataTest_SetNormalDiff", &thr->basic.scap_rawdata_normal_diff_check);
    FTS_TEST_INFO("Scap raw data,SDT(%d,%d),hybrid(%d,%d),Normal_diff(%d,%d)",
                  thr->basic.scap_rawdata_sdt_min, thr->basic.scap_rawdata_sdt_max,
                  thr->basic.scap_rawdata_hybrid_min, thr->basic.scap_rawdata_hybrid_max,
                  thr->basic.scap_rawdata_normal_diff_min, thr->basic.scap_rawdata_normal_diff_max);

    get_value_basic("InitialRawdataTest_Min", &thr->basic.initial_rawdata_min);
    get_value_basic("InitialRawdataTest_Max", &thr->basic.initial_rawdata_max);
    get_value_basic("InitialRawdataTest_Fre", &thr->basic.initialRawdata_fre);

    get_value_basic("NoiseTest_Max", &thr->basic.noise_max);
    get_value_basic("NoiseTest_Frames", &thr->basic.noise_framenum);
    get_value_basic("NoiseTest_FwNoiseMode", &thr->basic.noise_mode);
    get_value_basic("Polling_Frequency", &thr->basic.noise_polling);
    FTS_TEST_INFO("noise_max:%d,frame_num:%d,noise_mode:%d,polling:%d", thr->basic.noise_max,
                  thr->basic.noise_framenum, thr->basic.noise_mode, thr->basic.noise_polling);

    get_value_basic("RawShift_Fre", &thr->basic.rawshift_fre);
    get_value_basic("RawShift_Fre_Frames", &thr->basic.rawshift_fre_frames);
    get_value_basic("RawShift_Fre_Threshold", &thr->basic.rawshift_fre_threshold);
    get_value_basic("RawShift_Fre_Fre0", &thr->basic.rawshift_fre_fre0);
    get_value_basic("RawShift_Fre_Fre1", &thr->basic.rawshift_fre_fre1);
    get_value_basic("RawShift_Fre_Fre2", &thr->basic.rawshift_fre_fre2);
    get_value_basic("RawShift_Fre_Fre3", &thr->basic.rawshift_fre_fre3);
    get_value_basic("RawShift_Fre_Fre4", &thr->basic.rawshift_fre_fre4);
    get_value_basic("RawShift_Fre_Fre5", &thr->basic.rawshift_fre_fre5);
    get_value_basic("RawShift_PIC", &thr->basic.rawshift_pic);
    get_value_basic("RawShift_PIC_Frames", &thr->basic.rawshift_pic_frames);
    get_value_basic("RawShift_PIC_Threshold", &thr->basic.rawshift_pic_threshold);

    get_value_basic("Auxiliary_Fre_Noise_Test_Scan_Mode", &thr->basic.auxiliary_fre_noise_scan_mode);
    get_value_basic("Auxiliary_Fre_Noise_Test_Frames", &thr->basic.auxiliary_fre_noise_framenum);

    get_value_basic("Auxiliary_Fre_Noise_Test_Fre0", &thr->basic.auxiliary_fre_noise_test_fre0);
    get_value_basic("Auxiliary_Fre_Noise_Test_Fre0_Threshold", &thr->basic.auxiliary_fre_noise_test_fre0_threshold);

    get_value_basic("Auxiliary_Fre_Noise_Test_Fre1", &thr->basic.auxiliary_fre_noise_test_fre1);
    get_value_basic("Auxiliary_Fre_Noise_Test_Fre1_Threshold", &thr->basic.auxiliary_fre_noise_test_fre1_threshold);

    get_value_basic("Auxiliary_Fre_Noise_Test_Fre2", &thr->basic.auxiliary_fre_noise_test_fre2);
    get_value_basic("Auxiliary_Fre_Noise_Test_Fre2_Threshold", &thr->basic.auxiliary_fre_noise_test_fre2_threshold);

    get_value_basic("Auxiliary_Fre_Noise_Test_Fre3", &thr->basic.auxiliary_fre_noise_test_fre3);
    get_value_basic("Auxiliary_Fre_Noise_Test_Fre3_Threshold", &thr->basic.auxiliary_fre_noise_test_fre3_threshold);

    get_value_basic("Auxiliary_Fre_Noise_Test_Fre4", &thr->basic.auxiliary_fre_noise_test_fre4);
    get_value_basic("Auxiliary_Fre_Noise_Test_Fre4_Threshold", &thr->basic.auxiliary_fre_noise_test_fre4_threshold);

    get_value_basic("Auxiliary_Fre_Noise_Test_Fre5", &thr->basic.auxiliary_fre_noise_test_fre5);
    get_value_basic("Auxiliary_Fre_Noise_Test_Fre5_Threshold", &thr->basic.auxiliary_fre_noise_test_fre5_threshold);

    ft5883_read_lockdown(fts_ftest->lockdown_info, sizeof(fts_ftest->lockdown_info));

    return 0;
}

static void save_data_ft5883(char *buf, int *data_length)
{
    struct fts_test *tdata = fts_ftest;
    struct item_error_result *rawdata_result = &tdata->rawdata_error_result;
    struct item_error_result *noise_result = &tdata->noise_error_result;
    struct item_error_result *tx_linearity_result = &tdata->tx_linearity_error_result;
    struct item_error_result *rx_linearity_result = &tdata->rx_linearity_error_result;
    struct item_error_result *cb_on_result = &tdata->cb_on_error_result;
    struct item_error_result *cb_off_result = &tdata->cb_off_error_result;
    struct item_error_result *cb_sdt_result = &tdata->cb_sdt_error_result;
    struct item_error_result *cb_hybrid_result = &tdata->cb_hybrid_error_result;
    struct item_error_result *cb_normal_diff_result = &tdata->cb_normal_diff_error_result;
    struct item_error_result *scap_rawdata_on_result = &tdata->scap_rawdata_on_error_result;
    struct item_error_result *scap_rawdata_off_result = &tdata->scap_rawdata_off_error_result;
    struct item_error_result *scap_rawdata_sdt_result = &tdata->scap_rawdata_sdt_error_result;
    struct item_error_result *scap_rawdata_hybrid_result = &tdata->scap_rawdata_hybrid_error_result;
    struct item_error_result *scap_rawdata_normal_diff_result = &tdata->scap_rawdata_normal_diff_error_result;
    struct item_error_result *af_noise_result = NULL;
    struct item_error_result *short_result = &tdata->short_error_result;
    struct item_error_result *rawshift_pic_result = &tdata->rawshift_pic_error_result;
    struct item_error_result *rawshift_freq_result = &tdata->rawshift_freq_error_result;
    struct item_error_result *initial_rawdata_result = &tdata->initial_rawdata_error_result;

    struct mc_sc_testitem *test_item = &tdata->ic.mc_sc.u.item;
    struct mc_sc_threshold *thr = &fts_ftest->ic.mc_sc.thr;
    u32 cnt = 0;
    u32 tmp_cnt = 0;
    int *tmp_data = NULL;
    int line_num = 11;
    int i = 0;
    int j = 0;
    int offset = 0;
    u8 tx = tdata->node.tx_num;
    u8 rx = tdata->node.rx_num;
    u8 sc_rx = (tdata->sc_node.tx_num > tdata->sc_node.rx_num) ? tdata->sc_node.tx_num : tdata->sc_node.rx_num;

    /* line 1 */
    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ECC, 85, 170, IC Name, %s, IC Code, %x\n", tdata->ini.ic_name, 0);

    /*line 2*/
    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "TestItem Num, %d, ", tdata->csv_item_cnt);
    if (true == test_item->rawdata_test) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "Rawdata Test", CODE_M_RAWDATA_TEST, tx,
                        rx, line_num, 2);
        line_num += tx;
    }

    if (true == test_item->rawdata_uniformity_test) {
        if (thr->basic.uniformity_check_tx) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ",
                            "Rawdata Uniformity Test", CODE_M_RAWDATA_UNIFORMITY_TEST, tx, rx, line_num, 1);
            line_num += tx;
        }
        if (thr->basic.uniformity_check_rx) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ",
                            "Rawdata Uniformity Test", CODE_M_RAWDATA_UNIFORMITY_TEST, tx, rx, line_num, 2);
            line_num += tx;
        }
    }

    if (true == test_item->initial_rawdata_test) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "Initial Rawdata Test",
                        CODE_M_INITIAL_RAWDATA_TEST, tx, rx, line_num, 1);
        line_num += tx;
    }

    if (true == test_item->noise_test) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "Noise Test", CODE_M_NOISE_TEST, tx, rx,
                        line_num, 1);
        line_num += tx;

        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "Null Noise", 41, 1, 1, line_num, 1);
        line_num += 1;
    }

    if (true == test_item->auxiliary_freq_noise_test) {
        if (tdata->csv_item_af_noise & 0x01) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "Auxiliary Freq0 Noise Test",
                            CODE_M_AF_NOISE_TEST, tx, rx,
                            line_num, 1);
            line_num += tx;
        }


        if (tdata->csv_item_af_noise & 0x02) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "Auxiliary Freq1 Noise Test",
                            CODE_M_AF_NOISE_TEST, tx, rx,
                            line_num, 1);
            line_num += tx;
        }


        if (tdata->csv_item_af_noise & 0x02) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "Auxiliary Freq2 Noise Test",
                            CODE_M_AF_NOISE_TEST, tx, rx,
                            line_num, 1);
            line_num += tx;
        }


        if (tdata->csv_item_af_noise & 0x04) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "Auxiliary Freq3 Noise Test",
                            CODE_M_AF_NOISE_TEST, tx, rx,
                            line_num, 1);
            line_num += tx;
        }


        if (tdata->csv_item_af_noise & 0x10) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "Auxiliary Freq4 Noise Test",
                            CODE_M_AF_NOISE_TEST, tx, rx,
                            line_num, 1);
            line_num += tx;
        }


        if (tdata->csv_item_af_noise & 0x20) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "Auxiliary Freq5 Noise Test",
                            CODE_M_AF_NOISE_TEST, tx, rx,
                            line_num, 1);
            line_num += tx;
        }
    }


    if (true == test_item->scap_rawdata_test) {
        if (tdata->csv_item_sraw & 0x01) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP Rawdata Test",
                            CODE_M_SCAP_RAWDATA_TEST, 2, sc_rx, line_num, 1);
            line_num += 2;
        }

        if (tdata->csv_item_sraw & 0x02) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP Rawdata Test",
                            CODE_M_SCAP_RAWDATA_TEST, 2, sc_rx, line_num, 2);
            line_num += 2;
        }

        if (tdata->csv_item_sraw & 0x04) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP Rawdata Test",
                            CODE_M_SCAP_RAWDATA_TEST, 2, sc_rx, line_num, 3);
            line_num += 2;
        }
        if (tdata->csv_item_sraw & 0x08) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP Rawdata Test",
                            CODE_M_SCAP_RAWDATA_TEST, 2, sc_rx, line_num, 4);
            line_num += 2;
        }

        if (tdata->csv_item_sraw & 0x10) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP Rawdata Test",
                            CODE_M_SCAP_RAWDATA_TEST, 2, sc_rx, line_num, 5);
            line_num += 2;
        }
    }

    if (true == test_item->scap_cb_test) {
        if (tdata->csv_item_scb & 0x01) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP CB Test", CODE_M_SCAP_CB_TEST, 2,
                            sc_rx, line_num, 1);
            line_num += 2;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP CB Test", CODE_M_SCAP_CB_TEST, 2,
                            1, line_num, 2);
            line_num += 2;
        }

        if (tdata->csv_item_scb & 0x02) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP CB Test", CODE_M_SCAP_CB_TEST, 2,
                            sc_rx, line_num, 3);
            line_num += 2;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP CB Test", CODE_M_SCAP_CB_TEST, 2,
                            1, line_num, 4);
            line_num += 2;
        }

        if (tdata->csv_item_scb & 0x04) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP CB Test", CODE_M_SCAP_CB_TEST, 2,
                            sc_rx, line_num, 5);
            line_num += 2;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP CB Test", CODE_M_SCAP_CB_TEST, 2,
                            1, line_num, 6);
            line_num += 2;
        }
        if (tdata->csv_item_scb & 0x08) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP CB Test", CODE_M_SCAP_CB_TEST, 2,
                            sc_rx, line_num, 7);
            line_num += 2;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP CB Test", CODE_M_SCAP_CB_TEST, 2,
                            1, line_num, 8);
            line_num += 2;
        }

        if (tdata->csv_item_scb & 0x10) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP CB Test", CODE_M_SCAP_CB_TEST, 2,
                            sc_rx, line_num, 9);
            line_num += 2;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "SCAP CB Test", CODE_M_SCAP_CB_TEST, 2,
                            1, line_num, 10);
            line_num += 2;
        }
    }

    if (true == test_item->rawshift_test) {

        if (thr->basic.rawshift_pic) {
            if (tdata->csv_item_srawpic & 0x01) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift PIC Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 1);
                line_num += tx;
            }

            if (tdata->csv_item_srawpic & 0x02) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift PIC Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 2);
                line_num += tx;
            }

            if (tdata->csv_item_srawpic & 0x04) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift PIC Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 3);
                line_num += tx;
            }
        }

        if (thr->basic.rawshift_fre) {
            if (tdata->csv_item_srawfre & 0x01) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift Fre Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 1);
                line_num += tx;
            }

            if (tdata->csv_item_srawfre & 0x02) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift Fre Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 2);
                line_num += tx;
            }

            if (tdata->csv_item_srawfre & 0x04) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift Fre Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 3);
                line_num += tx;
            }

            if (tdata->csv_item_srawfre & 0x08) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift Fre Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 4);
                line_num += tx;
            }

            if (tdata->csv_item_srawfre & 0x10) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift Fre Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 5);
                line_num += tx;
            }

            if (tdata->csv_item_srawfre & 0x20) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift Fre Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 6);
                line_num += tx;
            }

            if (tdata->csv_item_srawfre & 0x40) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift Fre Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 7);
                line_num += tx;
            }

            if (tdata->csv_item_srawfre & 0x80) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift Fre Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 8);
                line_num += tx;
            }

            if (tdata->csv_item_srawfre & 0x0100) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%s, %d, %d, %d, %d, %d, ", "RawShift Fre Test", CODE_M_SRAWSHIFT_TEST,
                                tx, rx,
                                line_num, 9);
                line_num += tx;
            }
        }
    }

    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n\n\n\n\n\n\n\n\n");

    /*data*/
    if (true == test_item->rawdata_test && tdata->item1_data) {
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->item1_data[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
    }

    if (true == test_item->rawdata_uniformity_test && tdata->item2_data) {
        tmp_cnt = 0;
        if (thr->basic.uniformity_check_tx) {
            tmp_data = tdata->item2_data + tmp_cnt;
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }
            tmp_cnt += tdata->node.node_num;
        }

        if (thr->basic.uniformity_check_rx) {
            tmp_data = tdata->item2_data + tmp_cnt;
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }
            tmp_cnt += tdata->node.node_num;
        }
    }

    if (true == test_item->initial_rawdata_test && tdata->item5_data) {
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->item5_data[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
    }

    if (true == test_item->noise_test && tdata->item6_data) {
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->item6_data[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }

        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tdata->null_noise_max);
    }

    if (true == test_item->auxiliary_freq_noise_test && tdata->item7_data) {
        for (j = 0; j < 6; j++) {
            if (tdata->csv_item_af_noise & (1 << j)) {
                offset = tdata->node.node_num * j;
                for (i = 0; i < tdata->node.node_num; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->item7_data[i + offset]);
                    if (((i + 1) % tdata->node.rx_num) == 0)
                        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
                }
            }
        }
    }

    if (true == test_item->scap_rawdata_test && tdata->item4_data) {
        tmp_cnt = 0;
        if (tdata->csv_item_sraw & 0x01) {
            tmp_data = tdata->item4_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (tdata->csv_item_sraw & 0x02) {
            tmp_data = tdata->item4_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (tdata->csv_item_sraw & 0x04) {
            tmp_data = tdata->item4_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (tdata->csv_item_sraw & 0x08) {
            tmp_data = tdata->item4_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (tdata->csv_item_sraw & 0x10) {
            tmp_data = tdata->item4_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }
    }

    if (true == test_item->scap_cb_test && tdata->item3_data) {
        tmp_cnt = 0;
        if (tdata->csv_item_scb & 0x01) {
            tmp_data = tdata->item3_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            tmp_data = tdata->item3_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tmp_data[0]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tmp_data[tdata->sc_node.rx_num]);

            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (tdata->csv_item_scb & 0x02) {
            tmp_data = tdata->item3_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            tmp_data = tdata->item3_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tmp_data[0]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tmp_data[tdata->sc_node.rx_num]);
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (tdata->csv_item_scb & 0x04) {
            tmp_data = tdata->item3_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            tmp_data = tdata->item3_data + tmp_cnt;

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tmp_data[0]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tmp_data[tdata->sc_node.rx_num]);
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (tdata->csv_item_scb & 0x08) {
            tmp_data = tdata->item3_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            tmp_data = tdata->item3_data + tmp_cnt;

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tmp_data[0]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tmp_data[tdata->sc_node.rx_num]);
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (tdata->csv_item_scb & 0x10) {
            tmp_data = tdata->item3_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            tmp_data = tdata->item3_data + tmp_cnt;

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tmp_data[0]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tmp_data[tdata->sc_node.rx_num]);
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }
    }

    if (true == test_item->rawshift_test) {
        if (true == thr->basic.rawshift_pic) {
            if (tdata->csv_item_srawpic & 0x01) {
                for (i = 0; i < tdata->node.node_num; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->raws_data_pic[1][i]);
                    if (((i + 1) % tdata->node.rx_num) == 0)
                        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
                }
            }

            if (tdata->csv_item_srawpic & 0x02) {
                for (i = 0; i < tdata->node.node_num; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->raws_data_pic[0][i]);
                    if (((i + 1) % tdata->node.rx_num) == 0)
                        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
                }
            }

            if (tdata->csv_item_srawpic & 0x04) {
                for (i = 0; i < tdata->node.node_num; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->raws_data_pic[2][i]);
                    if (((i + 1) % tdata->node.rx_num) == 0)
                        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
                }
            }
        }

        if (true == thr->basic.rawshift_fre && tdata->item8_data) {

            for (j = 0; j < 9; j++) {
                if (tdata->csv_item_srawfre & (1 << j)) {
                    offset = tdata->node.node_num * j;
                    for (i = 0; i < tdata->node.node_num; i++) {
                        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->item8_data[i + offset]);
                        if (((i + 1) % tdata->node.rx_num) == 0)
                            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
                    }
                }
            }
        }
    }

    // test result
    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n\n\n");
    if (tdata->itemresult == 0)
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "TP test result: OK\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "TP test result: NG\n");

    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "IC name: %s\n", tdata->ini.ic_name);
    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Version: 0x%x\n", tdata->fw_ver);
    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Lockdown info: ");
    for (i = 0; i < sizeof(fts_ftest->lockdown_info); i++) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "0x%x ", fts_ftest->lockdown_info[i]);
    }
    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");

    if (tdata->itemresult & (RAWDATA_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"rawdata test\" reslut=NG\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"rawdata test\" reslut=OK\n");

    if (tdata->itemresult & (UNIFORMITY_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"uniformity test\" reslut=NG\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"uniformity test\" reslut=OK\n");

    if (tdata->itemresult & (INITIAL_RAWDATA_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"initial rawdata test\" reslut=NG\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"initial rawdata test\" reslut=OK\n");

    if (tdata->itemresult & (NOISE_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"noise test\" reslut=NG\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"noise test\" reslut=OK\n");

    if (tdata->itemresult & (SCAP_RAWDATA_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"scap rawdata test\" reslut=NG\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"scap rawdata test\" reslut=OK\n");

    if (tdata->itemresult & (CB_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"cb test\" reslut=NG\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"cb test\" reslut=OK\n");

    if (tdata->itemresult & (SHORT_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"short test\" reslut=NG\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"short test\" reslut=OK\n");

    if (tdata->itemresult & (RST_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"reset test\" reslut=NG\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"reset test\" reslut=OK\n");

    if (tdata->itemresult & (RAW_SHIFT_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"rawshift test\" reslut=NG\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"rawshift test\" reslut=OK\n");

    if (tdata->itemresult & (AF_NOISE_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"auxiliary freq noise test\" reslut=NG\n");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Item name=\"auxiliary freq noise test\" reslut=OK\n");


    //item limit
    if (true == test_item->rawdata_test && thr->rawdata_h_max) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxRawdataLimitStart\n");
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->rawdata_h_max[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxRawdataLimitEnd\n");

        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinRawdataLimitStart\n");
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->rawdata_h_min[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinRawdataLimitEnd\n");
    }

    if (true == test_item->rawdata_uniformity_test && thr->tx_linearity_max) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxTxLinearityLimitStart\n");
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->tx_linearity_max[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxTxLinearityLimitEnd\n");

        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinTxLinearityLinitStart\n");
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->tx_linearity_min[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinTxLinearityLimitEnd\n");
    }

    if (true == test_item->rawdata_uniformity_test && thr->rx_linearity_max) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxRxLinearityLimitStart\n");
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->rx_linearity_max[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxRxLinearityLimitEnd\n");

        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinRxLinearityLinitStart\n");
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->rx_linearity_min[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinRxLinearityLimitEnd\n");
    }

    if (true == test_item->initial_rawdata_test && thr->initial_rawdata_max) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxInitialRawdataLimitStart\n");
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->initial_rawdata_max[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxInitialRawdataLimitEnd\n");

        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinInitialRawdataLimitStart\n");
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->initial_rawdata_min[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinInitialRawdataLimitEnd\n");
    }

    if (true == test_item->scap_cb_test && thr->scap_cb_on_max) {
        if (tdata->csv_item_scb & 0x01) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapCBOnLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_on_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_on_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapCBOnLimitEnd\n");

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapCBOnLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_on_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_on_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapCBOnLimitEnd\n");
        }

        if (tdata->csv_item_scb & 0x02) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapCBOffLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_off_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_off_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapCBOffLimitEnd\n");

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapCBOffLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_off_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_off_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapCBOffLimitEnd\n");
        }

        if (tdata->csv_item_scb & 0x04) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapCBSdtLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_sdt_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_sdt_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapCBSdtLimitEnd\n");

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapCBSdtLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_sdt_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_sdt_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapCBSdtLimitEnd\n");
        }

        if (tdata->csv_item_scb & 0x08) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapCBHybridLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_hybrid_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_hybrid_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapCBHybridLimitEnd\n");

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapCBHybridLinitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_hybrid_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_hybrid_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapCBHybridLimitEnd\n");
        }

        if (tdata->csv_item_scb & 0x10) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapCBNormalDiffLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_normal_diff_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_normal_diff_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapCBNormalDiffLimitEnd\n");

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapCBNormalDiffLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_normal_diff_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_cb_normal_diff_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapCBNormalDiffLimitEnd\n");
        }
    }

    if (true == test_item->scap_rawdata_test && thr->scap_rawdata_on_max) {
        if (tdata->csv_item_sraw & 0x01) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapRawdataOnLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_on_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_on_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapRawdataOnLimitEnd\n");

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapRawdataOnLinitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_on_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_on_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapRawdataOnLimitEnd\n");
        }

        if (tdata->csv_item_sraw & 0x02) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapRawdataOffLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_off_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_off_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapRawdataOffLimitEnd\n");

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapRawdataOffLinitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_off_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_off_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapRawdataOffLimitEnd\n");
        }

        if (tdata->csv_item_sraw & 0x04) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapRawdataSdtLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_sdt_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_sdt_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapRawdataSdtLimitEnd\n");

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapRawdataSdtLinitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_sdt_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_sdt_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapRawdataSdtLimitEnd\n");
        }

        if (tdata->csv_item_sraw & 0x08) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapRawdataHybridLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_hybrid_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_hybrid_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapRawdataHybridLimitEnd\n");

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapRawdataHybridLinitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_hybrid_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_hybrid_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapRawdataHybridLimitEnd\n");
        }

        if (tdata->csv_item_sraw & 0x10) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapRawdataNormalDiffLimitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_normal_diff_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_normal_diff_max[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxScapRawdataNormalDiffLimitEnd\n");

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapRawdataNormalDiffLinitStart\n");
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_normal_diff_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->scap_rawdata_normal_diff_min[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinScapRawdataNormalDiffLimitEnd\n");
        }
    }

    if (true == test_item->noise_test && thr->noise_max) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxNoiseLimitStart\n");
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->noise_max[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MaxNoiseLimitEnd\n");

        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinNoiseLimitStart\n");
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", thr->noise_min[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "MinNoiseLimitEnd\n");
    }

    //data record
    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ItemDataRecord\n");
    if (true == test_item->rawdata_test && tdata->item1_data) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawDataRecord max=%d min=%d\n", tdata->result_rawdata_max,
                        tdata->result_rawdata_min);
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->item1_data[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }

        if (rawdata_result->error_data_cnt) {
            for (i = 0; i < rawdata_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  node(%4d  %4d)=%5d  range=(%5d  %5d)\n",
                                rawdata_result->error_data[i].col, rawdata_result->error_data[i].row, rawdata_result->error_data[i].cur,
                                rawdata_result->error_data[i].min, rawdata_result->error_data[i].max);
            }
        }
    }

    if (true == test_item->rawdata_uniformity_test && tdata->item2_data) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawdataUniformityDataRecord\n");
        tmp_cnt = 0;
        if (thr->basic.uniformity_check_tx) {
            tmp_data = tdata->item2_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Txlinearity max=%d min=%d\n", tdata->result_tx_linearity_max,
                            tdata->result_tx_linearity_min);
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }

            if (tx_linearity_result->error_data_cnt) {
                for (i = 0; i < tx_linearity_result->error_data_cnt; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  node(%4d  %4d)=%5d  range=(%5d  %5d)\n",
                                    tx_linearity_result->error_data[i].col, tx_linearity_result->error_data[i].row, tx_linearity_result->error_data[i].cur,
                                    tx_linearity_result->error_data[i].min, tx_linearity_result->error_data[i].max);
                }
            }

            tmp_cnt += tdata->node.node_num;
        }

        if (thr->basic.uniformity_check_rx) {
            tmp_data = tdata->item2_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "Rxlinearity max=%d min=%d\n", tdata->result_rx_linearity_max,
                            tdata->result_rx_linearity_min);
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }

            if (rx_linearity_result->error_data_cnt) {
                for (i = 0; i < rx_linearity_result->error_data_cnt; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  node(%4d  %4d)=%5d  range=(%5d  %5d)\n",
                                    rx_linearity_result->error_data[i].col, rx_linearity_result->error_data[i].row, rx_linearity_result->error_data[i].cur,
                                    rx_linearity_result->error_data[i].min, rx_linearity_result->error_data[i].max);
                }
            }

            tmp_cnt += tdata->node.node_num;
        }

        if (tdata->result_uniformity_min_max_hole < thr->basic.uniformity_min_max_hole)
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  min_max out of range  thr=%4d  current_value=%4d\n",
                            thr->basic.uniformity_min_max_hole, tdata->result_uniformity_min_max_hole);

    }

    if (true == test_item->initial_rawdata_test && tdata->item5_data) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "InitialRawdataRecord max=%d min=%d\n",
                        tdata->result_initial_rawdata_max, tdata->result_initial_rawdata_min);
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->item5_data[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }

        if (initial_rawdata_result->error_data_cnt) {
            for (i = 0; i < initial_rawdata_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  node(%4d  %4d)=%5d  range=(%5d  %5d)\n",
                                initial_rawdata_result->error_data[i].col, initial_rawdata_result->error_data[i].row,
                                initial_rawdata_result->error_data[i].cur, initial_rawdata_result->error_data[i].min,
                                initial_rawdata_result->error_data[i].max);
            }
        }
    }

    if (true == test_item->noise_test && tdata->item6_data) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "NoiseRecord max=%d min=%d\n", tdata->result_noise_max,
                        tdata->result_noise_min);
        for (i = 0; i < tdata->node.node_num; i++) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tdata->item6_data[i]);
            if (((i + 1) % tdata->node.rx_num) == 0)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
        }

        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,\n", tdata->null_noise_max);

        if (noise_result->error_data_cnt) {
            for (i = 0; i < noise_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  node(%4d  %4d)=%5d  range=(%5d  %5d)\n",
                                noise_result->error_data[i].col, noise_result->error_data[i].row, noise_result->error_data[i].cur,
                                noise_result->error_data[i].min, noise_result->error_data[i].max);
            }
        }
    }

    if (true == test_item->auxiliary_freq_noise_test && tdata->item7_data) {

        for (j = 0; j < 6; j++) {
            switch (j) {
            case 0:
                if (!thr->basic.auxiliary_fre_noise_test_fre0) {
                    continue;
                }
                break;

            case 1:
                if (!thr->basic.auxiliary_fre_noise_test_fre1) {
                    continue;
                }
                break;

            case 2:
                if (!thr->basic.auxiliary_fre_noise_test_fre2) {
                    continue;
                }
                break;

            case 3:
                if (!thr->basic.auxiliary_fre_noise_test_fre3) {
                    continue;
                }
                break;

            case 4:
                if (!thr->basic.auxiliary_fre_noise_test_fre4) {
                    continue;
                }
                break;

            case 5:
                if (!thr->basic.auxiliary_fre_noise_test_fre5) {
                    continue;
                }
                break;

            default:
                continue;
                break;
            }

            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "AuxiliaryFreq[%d]NoiseRecord max=%d min=%d\n", j,
                            tdata->result_af_noise_max[j], tdata->result_af_noise_min[j]);
            tmp_data = tdata->item7_data + tdata->node.node_num * j;
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }

            af_noise_result = &tdata->af_noise_error_result[j];
            if (af_noise_result->error_data_cnt) {
                for (i = 0; i < af_noise_result->error_data_cnt; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  node(%4d  %4d)=%5d  range=(%5d  %5d)\n",
                                    af_noise_result->error_data[i].col, af_noise_result->error_data[i].row, af_noise_result->error_data[i].cur,
                                    af_noise_result->error_data[i].min, af_noise_result->error_data[i].max);
                }
            }

        }
    }

    if (true == test_item->scap_rawdata_test && tdata->item4_data) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapRawdataRecord\n");
        tmp_cnt = 0;
        if (tdata->csv_item_sraw & 0x01) {
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapRawdataOn max=%d min=%d\n", tdata->result_scap_rawdata_on_max,
                            tdata->result_scap_rawdata_on_min);
            tmp_data = tdata->item4_data + tmp_cnt;
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }
        if (scap_rawdata_on_result->error_data_cnt) {
            for (i = 0; i < scap_rawdata_on_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  CH%d=%5d  range=(%5d  %5d)\n",
                                scap_rawdata_on_result->error_data[i].col, scap_rawdata_on_result->error_data[i].cur,
                                scap_rawdata_on_result->error_data[i].min, scap_rawdata_on_result->error_data[i].max);
            }
        }

        if (tdata->csv_item_sraw & 0x02) {
            tmp_data = tdata->item4_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapRawdataOff max=%d min=%d\n", tdata->result_scap_rawdata_off_max,
                            tdata->result_scap_rawdata_off_min);
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (scap_rawdata_off_result->error_data_cnt) {
            for (i = 0; i < scap_rawdata_off_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  CH%d=%5d  range=(%5d  %5d)\n",
                                scap_rawdata_off_result->error_data[i].col, scap_rawdata_off_result->error_data[i].cur,
                                scap_rawdata_off_result->error_data[i].min, scap_rawdata_off_result->error_data[i].max);
            }
        }

        if (tdata->csv_item_sraw & 0x04) {
            tmp_data = tdata->item4_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapRawdataSdt max=%d min=%d\n", tdata->result_scap_rawdata_sdt_max,
                            tdata->result_scap_rawdata_sdt_min);
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (scap_rawdata_sdt_result->error_data_cnt) {
            for (i = 0; i < scap_rawdata_sdt_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  CH%d=%5d  range=(%5d  %5d)\n",
                                scap_rawdata_sdt_result->error_data[i].col, scap_rawdata_sdt_result->error_data[i].cur,
                                scap_rawdata_sdt_result->error_data[i].min, scap_rawdata_sdt_result->error_data[i].max);
            }
        }

        if (tdata->csv_item_sraw & 0x08) {
            tmp_data = tdata->item4_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapRawdataHybrid max=%d min=%d\n",
                            tdata->result_scap_rawdata_hybrid_max, tdata->result_scap_rawdata_hybrid_min);
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (scap_rawdata_hybrid_result->error_data_cnt) {
            for (i = 0; i < scap_rawdata_hybrid_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  CH%d=%5d  range=(%5d  %5d)\n",
                                scap_rawdata_hybrid_result->error_data[i].col, scap_rawdata_hybrid_result->error_data[i].cur,
                                scap_rawdata_hybrid_result->error_data[i].min, scap_rawdata_hybrid_result->error_data[i].max);
            }
        }

        if (tdata->csv_item_sraw & 0x10) {
            tmp_data = tdata->item4_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapRawdataNormalDiff max=%d min=%d\n",
                            tdata->result_scap_rawdata_normal_diff_max, tdata->result_scap_rawdata_normal_diff_min);
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;
        }

        if (scap_rawdata_normal_diff_result->error_data_cnt) {
            for (i = 0; i < scap_rawdata_normal_diff_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  CH%d=%5d  range=(%5d  %5d)\n",
                                scap_rawdata_normal_diff_result->error_data[i].col, scap_rawdata_normal_diff_result->error_data[i].cur,
                                scap_rawdata_normal_diff_result->error_data[i].min, scap_rawdata_normal_diff_result->error_data[i].max);
            }
        }
    }

    if (true == test_item->scap_cb_test && tdata->item3_data) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapCBRecord\n");
        tmp_cnt = 0;
        if (tdata->csv_item_scb & 0x01) {
            tmp_data = tdata->item3_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapCBOn max=%d min=%d\n", tdata->result_cb_on_max,
                            tdata->result_cb_on_min);
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            tmp_data = tdata->item3_data + tmp_cnt;
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            if (cb_on_result->error_data_cnt) {
                for (i = 0; i < cb_on_result->error_data_cnt; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  CH%d=%5d  range=(%5d  %5d)\n",
                                    cb_on_result->error_data[i].col, cb_on_result->error_data[i].cur, cb_on_result->error_data[i].min,
                                    cb_on_result->error_data[i].max);
                }
            }
        }

        if (tdata->csv_item_scb & 0x02) {
            tmp_data = tdata->item3_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapCBOff max=%d min=%d\n", tdata->result_cb_off_max,
                            tdata->result_cb_off_min);
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            tmp_data = tdata->item3_data + tmp_cnt;
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            if (cb_off_result->error_data_cnt) {
                for (i = 0; i < cb_off_result->error_data_cnt; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  CH%d=%5d  range=(%5d  %5d)\n",
                                    cb_off_result->error_data[i].col, cb_off_result->error_data[i].cur, cb_off_result->error_data[i].min,
                                    cb_off_result->error_data[i].max);
                }
            }
        }

        if (tdata->csv_item_scb & 0x04) {
            tmp_data = tdata->item3_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapCBSdt max=%d min=%d\n", tdata->result_cb_sdt_max,
                            tdata->result_cb_sdt_min);
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < 2 * tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            tmp_data = tdata->item3_data + tmp_cnt;
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            if (cb_sdt_result->error_data_cnt) {
                for (i = 0; i < cb_sdt_result->error_data_cnt; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  CH%d=%5d  range=(%5d  %5d)\n",
                                    cb_sdt_result->error_data[i].col, cb_sdt_result->error_data[i].cur, cb_sdt_result->error_data[i].min,
                                    cb_sdt_result->error_data[i].max);
                }
            }
        }

        if (tdata->csv_item_scb & 0x08) {
            tmp_data = tdata->item3_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapCBHybrid max=%d min=%d\n", tdata->result_cb_hybrid_max,
                            tdata->result_cb_hybrid_min);
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            tmp_data = tdata->item3_data + tmp_cnt;
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            if (cb_hybrid_result->error_data_cnt) {
                for (i = 0; i < cb_hybrid_result->error_data_cnt; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  CH%d=%5d  range=(%5d  %5d)\n",
                                    cb_hybrid_result->error_data[i].col, cb_hybrid_result->error_data[i].cur, cb_hybrid_result->error_data[i].min,
                                    cb_hybrid_result->error_data[i].max);
                }
            }
        }

        if (tdata->csv_item_scb & 0x10) {
            tmp_data = tdata->item3_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ScapCBNormalDiff max=%d min=%d\n", tdata->result_cb_normal_diff_max,
                            tdata->result_cb_normal_diff_min);
            for (i = 0; i < tdata->sc_node.rx_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            for (i = tdata->sc_node.rx_num; i < tdata->sc_node.node_num; i++)
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            tmp_data = tdata->item3_data + tmp_cnt;
            tmp_cnt += tdata->sc_node.node_num + tdata->sc_node.rx_num;

            if (cb_normal_diff_result->error_data_cnt) {
                for (i = 0; i < cb_normal_diff_result->error_data_cnt; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  CH%d=%5d  range=(%5d  %5d)\n",
                                    cb_normal_diff_result->error_data[i].col, cb_normal_diff_result->error_data[i].cur,
                                    cb_normal_diff_result->error_data[i].min, cb_normal_diff_result->error_data[i].max);
                }
            }
        }
    }

    if (true == thr->basic.rawshift_pic) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawshiftPicRecord\n");
        tmp_cnt = 0;
        if (tdata->csv_item_srawpic & 0x01) {
            tmp_data = tdata->raws_data_pic[0];
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawshiftPic white max=%d min=%d\n", tdata->result_srawpic_white_max,
                            tdata->result_srawpic_white_min);
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }
            tmp_cnt += tdata->node.node_num;
        }

        if (tdata->csv_item_srawpic & 0x02) {
            // tmp_data = tdata->item9_data + tmp_cnt;
            tmp_data = tdata->raws_data_pic[1];
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawshiftPic black max=%d min=%d\n", tdata->result_srawpic_black_max,
                            tdata->result_srawpic_black_min);
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }
            tmp_cnt += tdata->node.node_num;
        }

        if (tdata->csv_item_srawpic & 0x04) {
            // tmp_data = tdata->item9_data + tmp_cnt;
            tmp_data = tdata->raws_data_pic[2];
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawshiftPic max=%d min=%d\n", tdata->result_srawpic_wb_max,
                            tdata->result_srawpic_wb_min);
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }
            tmp_cnt += tdata->node.node_num;
        }
        rawshift_pic_result = &tdata->rawshift_pic_error_result;
        if (rawshift_pic_result->error_data_cnt) {
            for (i = 0; i < rawshift_pic_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  node(%4d  %4d)=%5d  range=(%5d  %5d)\n",
                                rawshift_pic_result->error_data[i].col, rawshift_pic_result->error_data[i].row,
                                rawshift_pic_result->error_data[i].cur, rawshift_pic_result->error_data[i].min,
                                rawshift_pic_result->error_data[i].max);
            }
        }
    }

    if (true == thr->basic.rawshift_fre && tdata->item8_data) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawshiftFreqRecord\n");
        tmp_cnt = 0;
        for (j = 0; j < 6; j++) {
            if (tdata->csv_item_srawfre & (1 << j)) {
                tmp_data = tdata->item8_data + tmp_cnt;
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawshiftFre%d max=%d min=%d\n", j, tdata->result_srawfreq_max[j],
                                tdata->result_srawfreq_min[j]);
                for (i = 0; i < tdata->node.node_num; i++) {
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                    if (((i + 1) % tdata->node.rx_num) == 0)
                        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
                }
                tmp_cnt += tdata->node.node_num;
            }
        }

        if (tdata->csv_item_srawfre & 0x40) {
            tmp_data = tdata->item8_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawshiftFreMax max=%d min=%d\n", tdata->result_srawfreq_max_max,
                            tdata->result_srawfreq_max_min);
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }
            tmp_cnt += tdata->node.node_num;
        }

        if (tdata->csv_item_srawfre & 0x80) {
            tmp_data = tdata->item8_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawshiftFreMin max=%d min=%d\n", tdata->result_srawfreq_min_max,
                            tdata->result_srawfreq_min_min);
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }
            tmp_cnt += tdata->node.node_num;
        }

        if (tdata->csv_item_srawfre & 0x100) {
            tmp_data = tdata->item8_data + tmp_cnt;
            cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "RawshiftFreAvg max=%d min=%d\n", tdata->result_srawfreq_avg_max,
                            tdata->result_srawfreq_avg_min);
            for (i = 0; i < tdata->node.node_num; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "%d,", tmp_data[i]);
                if (((i + 1) % tdata->node.rx_num) == 0)
                    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
            }
            tmp_cnt += tdata->node.node_num;
        }

        rawshift_freq_result = &tdata->rawshift_freq_error_result;
        if (rawshift_freq_result->error_data_cnt) {
            for (i = 0; i < rawshift_freq_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  node(%4d  %4d)=%5d  range=(%5d  %5d)\n",
                                rawshift_freq_result->error_data[i].col, rawshift_freq_result->error_data[i].row,
                                rawshift_freq_result->error_data[i].cur, rawshift_freq_result->error_data[i].min,
                                rawshift_freq_result->error_data[i].max);
            }
        }
    }

    if (true == test_item->short_test) {
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "ShortTestRecord\n");
        if (short_result->error_data_cnt) {
            for (i = 0; i < short_result->error_data_cnt; i++) {
                cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test fail  ch%4d=%5d < min=(%5d)\n", short_result->error_data[i].col,
                                short_result->error_data[i].cur, short_result->error_data[i].min);
            }
        }
    }

    if (tdata->itemresult == 0)
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test_result:[PASS]");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "test_result:[Failure]");

    if (tdata->itemresult & (RAWDATA_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-0F");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-0P");

    if (tdata->itemresult & (UNIFORMITY_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-1F");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-1P");

    if (tdata->itemresult & (INITIAL_RAWDATA_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-2F");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-2P");

    if (tdata->itemresult & (NOISE_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-3F");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-3P");

    if (tdata->itemresult & (SCAP_RAWDATA_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-4F");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-4P");

    if (tdata->itemresult & (CB_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-5F");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-5P");

    if (tdata->itemresult & (SHORT_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-6F");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-6P");

    if (tdata->itemresult & (RST_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-7F");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-7P");

    if (tdata->itemresult & (RAW_SHIFT_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-8F");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-8P");

    if (tdata->itemresult & (AF_NOISE_TEST_RESULT))
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-9F");
    else
        cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "-9P");

    cnt += snprintf(buf + cnt, CSV_BUFFER_LEN - cnt, "\n");
    *data_length = cnt;
    free_item_data(tdata);
}

static int ft5883_get_rawdata(bool is_raw, int *data_buffer, int byte_num)
{
    int ret = 0;
    int i = 0;
    u8 data_type = 0;
    u8 data_sel = 0;
    u8 fre = 0;
    u8 *data = NULL;
    int test_count = 0;
    data = (u8 *)fts_malloc(byte_num * sizeof(u8));
    if (data == NULL) {
        FTS_TEST_SAVE_ERR("raw/diff data buffer malloc fail\n");
        return -ENOMEM;
    }
    for (test_count = 0; test_count < FTS_TEST_MAX; test_count++) {
        memset(data, 0, byte_num * sizeof(u8));
        /* select rawdata */
        ret = fts_test_write_reg(FACTORY_REG_DATA_SELECT, is_raw ? 0x00 : 0x01);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("set fir fail,ret=%d\n", ret);
            goto restore_reg;
        }
        ret = start_scan();
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("scan fail\n");
            goto restore_reg;
        }
        ret = fts_test_write_reg(FACTORY_REG_LINE_ADDR, 0xAA);
        if (ret < 0)
            FTS_TEST_SAVE_ERR("write line addr fail\n");
        ret = fts_test_read(FACTORY_REG_RAWDATA_ADDR_MC_SC, data, byte_num);
        if (ret < 0) {
            FTS_TEST_SAVE_ERR("read mass data fail\n");
            goto restore_reg;
        }
        for (i = 0; i < byte_num; i = i + 2)
            data_buffer[i >> 1] = (int)(short)((data[i] << 8) + data[i + 1]);
        ret = 0;
restore_reg:
        ret = fts_test_write_reg(FACTORY_REG_FRE_LIST, fre);
        if (ret < 0)
            FTS_TEST_SAVE_ERR("restore 0x0A fail,ret=%d\n", ret);
        ret = fts_test_write_reg(FACTORY_REG_DATA_TYPE, data_type);
        if (ret < 0)
            FTS_TEST_SAVE_ERR("restore 0x5B fail,ret=%d\n", ret);
        ret = fts_test_write_reg(FACTORY_REG_DATA_SELECT, data_sel);
        if (ret < 0)
            FTS_TEST_SAVE_ERR("restore 0x06 fail,ret=%d\n", ret);

        if (ret < 0) {
            fts_reset_proc_for_test( 200);
            continue;
        } else
            break;
    }
    if (data) {
        fts_free(data);
    }
    return ret;
}

static int ft5883_data_dump(int *rawdata, int *differ_data)
{
    int ret = 0;
    struct fts_test *tdata = fts_ftest;
    FTS_TEST_FUNC_ENTER();
    ret = ft5883_get_rawdata(true, rawdata, tdata->node.node_num * 2);
    if (ret) {
        FTS_TEST_ERROR("get rawdata error!");
        goto out;
    }
    ret = ft5883_get_rawdata(false, differ_data, tdata->node.node_num * 2);
    if (ret) {
        FTS_TEST_ERROR("get differ_data error!");
        goto out;
    }
out:
    FTS_TEST_FUNC_EXIT();
    return ret;
}

struct test_funcs test_func_ft5883 = {
    .ctype = {0x98},
    .hwtype = IC_HW_MC_SC,
    .key_num_total = 0,
    .mc_sc_short_v2 = true,
    .cb_high_support = true,
    .param_update_support = true,
    .param_init = param_init_ft5883,
    .start_test = start_test_ft5883,
    .short_test = fts_short_test,
    .spi_test = fts_spi_test,
    .data_dump = ft5883_data_dump,
    .save_data_private = save_data_ft5883,
    .rawshift_fre_test = fts_rawshift_fre_test,
    .rawshift_pic_black_test = fts_rawshift_pic_black_test,
    .rawshift_pic_white_test = fts_rawshift_pic_white_test,
};
