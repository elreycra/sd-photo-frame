/* ESP-IDF's own register code for the chip, on registers in memory. Only what
 * needs a live controller is replaced, by the pretend one in pretend_sdmmc.c. */
#pragma once
#include_next "hal/sdmmc_ll.h"
void pretend_command(sdmmc_hw_cmd_t cmd);
uint32_t pretend_status(void);
void pretend_clear(uint32_t mask);
void pretend_enable(uint32_t mask, bool on);
uint32_t pretend_dma_status(void);
void pretend_clear_dma(uint32_t mask);
#define sdmmc_ll_set_command(hw, cmd) pretend_command(cmd)
#define sdmmc_ll_is_command_taken(hw) true
#define sdmmc_ll_get_intr_status(hw) pretend_status()
#define sdmmc_ll_clear_interrupt(hw, mask) pretend_clear(mask)
#define sdmmc_ll_enable_interrupt(hw, mask, on) pretend_enable(mask, on)
#define sdmmc_ll_get_idsts_interrupt_raw(hw) pretend_dma_status()
#define sdmmc_ll_clear_idsts_interrupt(hw, mask) pretend_clear_dma(mask)
#define sdmmc_ll_set_desc_addr(hw, address) ((void)(address))
#define sdmmc_ll_is_controller_reset_done(hw) true
#define sdmmc_ll_is_dma_reset_done(hw) true
#define sdmmc_ll_is_fifo_reset_done(hw) true
