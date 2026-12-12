/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     RTL8821C MAC, BB, RF and PCIe register definitions
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 *              Copyright (c) 2018-2019 Realtek Corporation (BSD-3-Clause, see COPYING.rtw88)
 */

#pragma once

#define RTW_BIT(n)                      (1UL << (n))

#define MASKBYTE0                       0x000000FFUL
#define MASKBYTE1                       0x0000FF00UL
#define MASKBYTE2                       0x00FF0000UL
#define MASKBYTE3                       0xFF000000UL
#define MASKLWORD                       0x0000FFFFUL
#define MASKHWORD                       0xFFFF0000UL
#define MASKDWORD                       0xFFFFFFFFUL
#define RFREG_MASK                      0x000FFFFFUL

/* Power sequence command definitions */
#define RTW_PWR_CMD_READ                0x00
#define RTW_PWR_CMD_WRITE               0x01
#define RTW_PWR_CMD_POLLING             0x02
#define RTW_PWR_CMD_DELAY               0x03
#define RTW_PWR_CMD_END                 0x04

#define RTW_PWR_DELAY_US                0
#define RTW_PWR_DELAY_MS                1

#define RTW_PWR_ADDR_MAC                0x00
#define RTW_PWR_ADDR_USB                0x01
#define RTW_PWR_ADDR_PCIE               0x02
#define RTW_PWR_ADDR_SDIO               0x03

#define RTW_PWR_INTF_SDIO_MSK           RTW_BIT(0)
#define RTW_PWR_INTF_USB_MSK            RTW_BIT(1)
#define RTW_PWR_INTF_PCI_MSK            RTW_BIT(2)
#define RTW_PWR_INTF_ALL_MSK            (RTW_BIT(0) | RTW_BIT(1) | RTW_BIT(2) | RTW_BIT(3))

#define RTW_PWR_CUT_TEST_MSK            RTW_BIT(0)
#define RTW_PWR_CUT_A_MSK               RTW_BIT(1)
#define RTW_PWR_CUT_B_MSK               RTW_BIT(2)
#define RTW_PWR_CUT_C_MSK               RTW_BIT(3)
#define RTW_PWR_CUT_D_MSK               RTW_BIT(4)
#define RTW_PWR_CUT_E_MSK               RTW_BIT(5)
#define RTW_PWR_CUT_F_MSK               RTW_BIT(6)
#define RTW_PWR_CUT_G_MSK               RTW_BIT(7)
#define RTW_PWR_CUT_ALL_MSK             0xFF

/* System configuration registers */
#define REG_SYS_ISO_CTRL                0x0000
#define REG_SYS_CTRL                    0x0000
#define BIT_FEN_EN                      RTW_BIT(26)
#define REG_SYS_FUNC_EN                 0x0002
#define BIT_FEN_BB_RSTB                 RTW_BIT(0)
#define BIT_FEN_BB_GLB_RST              RTW_BIT(1)
#define BIT_FEN_CPUEN                   RTW_BIT(2)
#define BIT_FEN_PCIEA                   RTW_BIT(6)
#define REG_SYS_PW_CTRL                 0x0004
#define BIT_PFM_WOWL                    RTW_BIT(3)
#define REG_SYS_CLK_CTRL                0x0008
#define BIT_CPU_CLK_EN                  RTW_BIT(14)
#define REG_RSV_CTRL                    0x001C
#define BIT_WLMCU_IOIF                  RTW_BIT(0)
#define REG_RF_CTRL                     0x001F
#define BIT_RF_EN                       RTW_BIT(0)
#define BIT_RF_RSTB                     RTW_BIT(1)
#define BIT_RF_SDM_RSTB                 RTW_BIT(2)
#define REG_AFE_CTRL1                   0x0024
#define BIT_MAC_CLK_SEL                 (RTW_BIT(20) | RTW_BIT(21))
#define BIT_SHIFT_MAC_CLK_SEL           20
#define MAC_CLK_HW_DEF_80M              0
#define MAC_CLK_SPEED                   80
#define REG_AFE_XTAL_CTRL               0x0024
#define REG_AFE_PLL_CTRL                0x0028
#define REG_EFUSE_CTRL                  0x0030
#define BIT_EF_FLAG                     RTW_BIT(31)
#define BIT_SHIFT_EF_ADDR               8
#define BIT_MASK_EF_ADDR                0x3FFUL
#define BITS_EF_ADDR                    (BIT_MASK_EF_ADDR << BIT_SHIFT_EF_ADDR)
#define BIT_MASK_EF_DATA                0xFFUL
#define REG_LDO_EFUSE_CTRL              0x0034
#define BIT_MASK_EFUSE_BANK_SEL         (RTW_BIT(8) | RTW_BIT(9))
#define REG_GPIO_MUXCFG                 0x0040
#define BIT_FSPI_EN                     RTW_BIT(19)
#define BIT_WLRFE_4_5_EN                RTW_BIT(2)
#define REG_LED_CFG                     0x004C
#define BIT_LNAON_SEL_EN                RTW_BIT(26)
#define BIT_PAPE_SEL_EN                 RTW_BIT(25)
#define REG_PAD_CTRL1                   0x0064
#define BIT_PAPE_WLBT_SEL               RTW_BIT(29)
#define BIT_LNAON_WLBT_SEL              RTW_BIT(28)
#define REG_WL_BT_PWR_CTRL              0x0068
#define REG_HCI_OPT_CTRL                0x0074
#define BIT_USB_SUS_DIS                 RTW_BIT(8)
#define REG_MCUFW_CTRL                  0x0080
#define BIT_MCUFWDL_EN                  RTW_BIT(0)
#define BIT_IMEM_DW_OK                  RTW_BIT(3)
#define BIT_IMEM_CHKSUM_OK              RTW_BIT(4)
#define BIT_DMEM_DW_OK                  RTW_BIT(5)
#define BIT_DMEM_CHKSUM_OK              RTW_BIT(6)
#define BIT_CHECK_SUM_OK                (BIT_IMEM_CHKSUM_OK | BIT_DMEM_CHKSUM_OK)
#define BIT_CPU_CLK_SEL                 (RTW_BIT(12) | RTW_BIT(13))
#define BIT_FW_DW_RDY                   RTW_BIT(14)
#define BIT_FW_INIT_RDY                 RTW_BIT(15)
#define BIT_BOOT_FSPI_EN                RTW_BIT(20)
#define FW_READY_MASK                   (0xFFFFUL & ~BIT_CPU_CLK_SEL)
#define FW_READY                        0xC078UL
#define REG_EFUSE_ACCESS                0x00CF
#define EFUSE_ACCESS_ON                 0x69
#define EFUSE_ACCESS_OFF                0x00
#define REG_WLRF1                       0x00EC
#define BIT_WLRF1_BBRF_EN               (RTW_BIT(24) | RTW_BIT(25) | RTW_BIT(26))
#define REG_SYS_CFG1                    0x00F0
#define BIT_MASK_CHIP_VER               0x0000F000UL
#define BIT_SHIFT_CHIP_VER              12
#define REG_CR                          0x0100
#define BIT_HCI_TXDMA_EN                RTW_BIT(0)
#define BIT_HCI_RXDMA_EN                RTW_BIT(1)
#define BIT_TXDMA_EN                    RTW_BIT(2)
#define BIT_RXDMA_EN                    RTW_BIT(3)
#define BIT_PROTOCOL_EN                 RTW_BIT(4)
#define BIT_SCHEDULE_EN                 RTW_BIT(5)
#define BIT_MACTXEN                     RTW_BIT(6)
#define BIT_MACRXEN                     RTW_BIT(7)
#define MAC_TRX_ENABLE                  (BIT_HCI_TXDMA_EN | BIT_HCI_RXDMA_EN | BIT_TXDMA_EN | \
                                         BIT_RXDMA_EN | BIT_PROTOCOL_EN | BIT_SCHEDULE_EN | \
                                         BIT_MACTXEN | BIT_MACRXEN)
#define BIT_ENSEC                       RTW_BIT(9)
#define BIT_CALTMR_EN                   RTW_BIT(10)
#define REG_CR_EXT                      0x1100
#define REG_PKT_BUFF_ACCESS_CTRL        0x0106
#define REG_TRXDMA_CTRL                 0x010C
#define BIT_RXDMA_AGG_EN                RTW_BIT(2)
#define REG_TXDMA_PQ_MAP                0x010C
#define REG_TRXFF_BNDY                  0x0114
#define REG_RXFF_BNDY                   0x011C
#define REG_FE1IMR                      0x0120
#define REG_FE1ISR                      0x0124
#define REG_CPWM                        0x012C
#define REG_FW_DBG7                     0x10FC
#define REG_HMETFR                      0x01CC
#define REG_HMEBOX0                     0x01D0
#define REG_HMEBOX0_EX                  0x01F0

/* TX/RX FIFO page & RQPN registers */
#define REG_FIFOPAGE_INFO_1             0x0230
#define REG_FIFOPAGE_INFO_2             0x0234
#define REG_FIFOPAGE_INFO_3             0x0238
#define REG_FIFOPAGE_INFO_4             0x023C
#define REG_FIFOPAGE_INFO_5             0x0240
#define REG_TXDMA_STATUS                0x0210
#define BTI_PAGE_OVF                    RTW_BIT(2)
#define REG_RQPN_CTRL_1                 0x0228
#define REG_RQPN_CTRL_2                 0x022C
#define BIT_LD_RQPN                     RTW_BIT(31)
#define REG_FIFOPAGE_CTRL_2             0x0204
#define BIT_BCN_VALID_V1                RTW_BIT(15)
#define REG_AUTO_LLT_V1                 0x0208
#define BIT_AUTO_INIT_LLT_V1            RTW_BIT(0)
#define REG_TXDMA_OFFSET_CHK            0x020C
#define REG_RXDMA_MODE                  0x0290
#define BIT_DMA_MODE                    RTW_BIT(1)
#define BIT_PKT_BUFF_ACCESS_EN          RTW_BIT(2)

/* PCIe DMA and interrupt registers */
#define RTK_PCI_HIMR0                   0x00B0
#define RTK_PCI_HISR0                   0x00B4
#define RTK_PCI_HIMR1                   0x00B8
#define RTK_PCI_HISR1                   0x00BC
#define RTK_PCI_HIMR2                   0x10B0
#define RTK_PCI_HISR2                   0x10B4
#define RTK_PCI_HIMR3                   0x10B8
#define RTK_PCI_HISR3                   0x10BC

#define IMR_ROK                         RTW_BIT(0)
#define IMR_RDU                         RTW_BIT(1)
#define IMR_VODOK                       RTW_BIT(2)
#define IMR_VIDOK                       RTW_BIT(3)
#define IMR_BEDOK                       RTW_BIT(4)
#define IMR_BKDOK                       RTW_BIT(5)
#define IMR_MGNTDOK                     RTW_BIT(6)
#define IMR_HIGHDOK                     RTW_BIT(7)
#define IMR_C2HCMD                      RTW_BIT(10)
#define IMR_HISR1_IND_INT               RTW_BIT(11)
#define IMR_BCNDOK0                     RTW_BIT(16)
#define IMR_RXFOVW                      RTW_BIT(8)
#define IMR_TXFOVW                      RTW_BIT(9)
#define IMR_RXERR                       RTW_BIT(10)
#define IMR_TXERR                       RTW_BIT(11)
#define IMR_H2CDOK                      RTW_BIT(16)

#define RTK_PCI_CTRL                    0x0300
#define BIT_RST_TRXDMA_INTF             RTW_BIT(20)
#define BIT_RX_TAG_EN                   RTW_BIT(15)
#define RTK_PCI_TXBD_DESA_BCNQ          0x0308
#define RTK_PCI_TXBD_DESA_MGMTQ         0x0310
#define RTK_PCI_TXBD_DESA_VOQ           0x0318
#define RTK_PCI_TXBD_DESA_VIQ           0x0320
#define RTK_PCI_TXBD_DESA_BEQ           0x0328
#define RTK_PCI_TXBD_DESA_BKQ           0x0330
#define RTK_PCI_RXBD_DESA_MPDUQ         0x0338
#define RTK_PCI_TXBD_DESA_HI0Q          0x0340
#define RTK_PCI_TXBD_DESA_H2CQ          0x1320

#define RTK_PCI_TXBD_NUM_MGMTQ          0x0380
#define RTK_PCI_RXBD_NUM_MPDUQ          0x0382
#define RTK_PCI_TXBD_BCN_WORK           0x0383
#define BIT_PCI_BCNQ_FLAG               RTW_BIT(4)
#define RTK_PCI_TXBD_NUM_VOQ            0x0384
#define RTK_PCI_TXBD_NUM_VIQ            0x0386
#define RTK_PCI_TXBD_NUM_BEQ            0x0388
#define RTK_PCI_TXBD_NUM_BKQ            0x038A
#define RTK_PCI_TXBD_NUM_HI0Q           0x038C
#define RTK_PCI_TXBD_RWPTR_CLR          0x039C
#define RTK_PCI_TXBD_NUM_H2CQ           0x1328
#define RTK_PCI_TXBD_H2CQ_CSR           0x1330
#define BIT_CLR_H2CQ_HOST_IDX           RTW_BIT(16)
#define BIT_CLR_H2CQ_HW_IDX             RTW_BIT(8)

#define RTK_PCI_TXBD_IDX_VOQ            0x03A0
#define RTK_PCI_TXBD_IDX_VIQ            0x03A4
#define RTK_PCI_TXBD_IDX_BEQ            0x03A8
#define RTK_PCI_TXBD_IDX_BKQ            0x03AC
#define RTK_PCI_TXBD_IDX_MGMTQ          0x03B0
#define RTK_PCI_RXBD_IDX_MPDUQ          0x03B4
#define RTK_PCI_TXBD_IDX_HI0Q           0x03B8
#define RTK_PCI_TXBD_IDX_H2CQ           0x132C

#define TRX_BD_IDX_MASK                 0x0FFFUL
#define RTK_PCI_TXBD_OWN_OFFSET         15

#define REG_RPWM_PCIE                   0x03D9
#define BIT_RPWM_TOGGLE                 RTW_BIT(7)

/* Protocol / EDCA / WMAC registers */
#define REG_FWHW_TXQ_CTRL               0x0420
#define BIT_EN_WR_FREE_TAIL             RTW_BIT(20)
#define REG_BCNQ_BDNY_V1                0x0424
#define REG_SPEC_SIFS                   0x0428
#define REG_RETRY_LIMIT                 0x042A
#define REG_DARFRC                      0x0430
#define REG_RARFRC                      0x0438
#define REG_RRSR                        0x0440
#define REG_ARFR0                       0x0444
#define REG_AMPDU_MAX_TIME_V1           0x0455
#define REG_BCNQ1_BDNY_V1               0x0456
#define REG_TX_HANG_CTRL                0x045E
#define BIT_EN_EOF_V1                   RTW_BIT(2)
#define REG_FAST_EDCA_VOVI_SETTING      0x1448
#define REG_FAST_EDCA_BEBK_SETTING      0x144C
#define REG_INIRTS_RATE_SEL             0x0480
#define REG_DATA_SC                     0x0483
#define REG_PROT_MODE_CTRL              0x04C8
#define REG_BAR_MODE_CTRL               0x04CC
#define REG_PRECNT_CTRL                 0x04E5
#define BIT_EN_PRECNT                   RTW_BIT(11)
#define REG_EDCA_VO_PARAM               0x0500
#define REG_EDCA_VI_PARAM               0x0504
#define REG_EDCA_BE_PARAM               0x0508
#define REG_EDCA_BK_PARAM               0x050C
#define REG_SIFS                        0x0514
#define BIT_SHIFT_SIFS_OFDM_CTX         8
#define BIT_SHIFT_SIFS_CCK_TRX          16
#define BIT_SHIFT_SIFS_OFDM_TRX         24
#define REG_PIFS                        0x0512
#define REG_SLOT                        0x051B
#define REG_TX_PTCL_CTRL                0x0520
#define BIT_SIFS_BK_EN                  RTW_BIT(12)
#define REG_TXPAUSE                     0x0522
#define REG_RD_NAV_NXT                  0x0544
#define REG_BCN_CTRL                    0x0550
#define BIT_DIS_TSF_UDT                 RTW_BIT(4)
#define BIT_EN_BCN_FUNCTION             RTW_BIT(3)
#define REG_USTIME_TSF                  0x055C
#define REG_RXTSF_OFFSET_CCK            0x055E
#define REG_DRVERLYINT                  0x0558
#define REG_BCNDMATIM                   0x0559
#define REG_TBTT_PROHIBIT               0x0540
#define BIT_SHIFT_TBTT_HOLD_TIME_AP     8
#define REG_TIMER0_SRC_SEL              0x05B4
#define BIT_TSFT_SEL_TIMER0             (RTW_BIT(4) | RTW_BIT(5) | RTW_BIT(6))
#define REG_TCR                         0x0604
#define REG_RCR                         0x0608
#define BIT_RCR_AAP                     RTW_BIT(0)
#define BIT_RCR_APM                     RTW_BIT(1)
#define BIT_RCR_AM                      RTW_BIT(2)
#define BIT_RCR_AB                      RTW_BIT(3)
#define BIT_RCR_ADD3                    RTW_BIT(4)
#define BIT_RCR_APWRMGT                 RTW_BIT(5)
#define BIT_RCR_CBSSID_DATA             RTW_BIT(6)
#define BIT_RCR_CBSSID_BCN              RTW_BIT(7)
#define BIT_RCR_ACRC32                  RTW_BIT(8)
#define BIT_RCR_AICV                    RTW_BIT(9)
#define BIT_RCR_ADF                     RTW_BIT(11)
#define BIT_RCR_ACF                     RTW_BIT(12)
#define BIT_RCR_AMF                     RTW_BIT(13)
#define BIT_RCR_HTC_LOC_CTRL            RTW_BIT(14)
#define BIT_RCR_APP_PHYSTS              RTW_BIT(28)
#define BIT_RCR_APP_ICV                 RTW_BIT(29)
#define BIT_RCR_APP_MIC                 RTW_BIT(30)
#define BIT_RCR_APPFCS                  RTW_BIT(31)
#define REG_RX_PKT_LIMIT                0x060C
#define REG_MACID                       0x0610
#define REG_BSSID                       0x0618
#define REG_MAR                         0x0620
#define REG_USTIME_EDCA                 0x0638
#define REG_ACKTO_CCK                   0x0639
#define REG_RXFLTMAP0                   0x06A0
#define REG_RXFLTMAP1                   0x06A2
#define REG_RXFLTMAP2                   0x06A4
#define REG_WMAC_TRXPTCL_CTL            0x0668
#define BIT_RFMOD                       (RTW_BIT(7) | RTW_BIT(8))
#define BIT_RFMOD_40M                   RTW_BIT(7)
#define BIT_RFMOD_80M                   RTW_BIT(8)
#define REG_WMAC_TRXPTCL_CTL_H          0x066C
#define REG_WMAC_OPTION_FUNCTION        0x07D0
#define REG_SND_PTCL_CTRL               0x0718
#define BIT_DIS_CHK_VHTSIGB_CRC         RTW_BIT(6)

/* CPU / DDMA / Firmware download registers */
#define REG_CPU_DMEM_CON                0x1080
#define REG_DMEM_CTRL                   0x1080
#define BIT_WL_PLATFORM_RST             RTW_BIT(16)
#define BIT_WL_RST                      RTW_BIT(16)
#define BIT_DDMA_EN                     RTW_BIT(8)
#define REG_DDMA_CH0SA                  0x1200
#define REG_DDMA_CH0DA                  0x1204
#define REG_DDMA_CH0CTRL                0x1208
#define BIT_MASK_DDMACH0_DLEN           0x0003FFFFUL
#define BIT_DDMACH0_CHKSUM_CONT         RTW_BIT(24)
#define BIT_DDMACH0_RESET_CHKSUM_STS    RTW_BIT(25)
#define BIT_DDMACH0_CHKSUM_STS          RTW_BIT(27)
#define BIT_DDMACH0_CHKSUM_EN           RTW_BIT(29)
#define BIT_DDMACH0_OWN                 RTW_BIT(31)
#define REG_H2CQ_CSR                    0x1330
#define BIT_H2CQ_FULL                   RTW_BIT(31)
#define OCPBASE_TXBUF_88XX              0x18780000UL
#define OCPBASE_DMEM_88XX               0x00200000UL
#define OCPBASE_IMEM_88XX               0x00000000UL

/* Baseband / PHY / RF registers (RTL8821C) */
#define REG_RXPSEL                      0x0808
#define BIT_RX_PSEL_RST                 (RTW_BIT(28) | RTW_BIT(29))
#define REG_RXCCAMSK                    0x0814
#define REG_ADCCLK                      0x08AC
#define REG_ADC160                      0x08C4
#define REG_ADC40                       0x08C8
#define REG_CHFIR                       0x08F0
#define REG_ACBB0                       0x0948
#define REG_ACBBRXFIR                   0x094C
#define REG_CCK0_FAREPORT               0x0A2C
#define REG_CCA_FLTR                    0x0A20
#define REG_TXSF2                       0x0A24
#define REG_TXSF6                       0x0A28
#define REG_ENTXCCK                     0x0A80
#define BTG_LNA                         0xFC84UL
#define WLG_LNA                         0x7532UL
#define REG_ENRXCCA                     0x0A84
#define BTG_CCA                         0x0EUL
#define WLG_CCA                         0x12UL
#define REG_CSRATIO                     0x0AAA
#define REG_TXFILTER                    0x0AAC
#define REG_RXSB                        0x0A00
#define REG_TXSCALE_A                   0x0C1C
#define REG_TXDFIR                      0x0C20
#define REG_CCK_CHECK                   0x0454
#define BIT_CHECK_CCK_EN                RTW_BIT(7)
#define REG_CLKTRK                      0x0860
#define REG_RFESEL0                     0x0CB0
#define REG_RFESEL8                     0x0CB4
#define REG_RFECTL                      0x0CB8
#define B_BTG_SWITCH                    RTW_BIT(16)
#define B_CTRL_SWITCH                   RTW_BIT(18)
#define B_WL_SWITCH                     (RTW_BIT(20) | RTW_BIT(22))
#define B_WLG_SWITCH                    RTW_BIT(21)
#define B_WLA_SWITCH                    RTW_BIT(23)
#define REG_RFEINV                      0x0CBC
#define REG_HSSI_READ                   0x08B0
#define REG_RF_SIPI_A                   0x0C90
#define REG_RF_READ_A                   0x0D08
#define REG_RF_BASE_A                   0x2800

/* RF registers */
#define RF_LUTDBG                       0xDF
#define RF_LUTWE2                       0xEE
#define RF_LUTWA                        0x33
#define RF_LUTWD0                       0x3F
#define RF_XTALX2                       0xB8
#define RF18_BAND_MASK                  (RTW_BIT(16) | RTW_BIT(9) | RTW_BIT(8))
#define RF18_BAND_2G                    0
#define RF18_BAND_5G                    (RTW_BIT(16) | RTW_BIT(8))
#define RF18_CHANNEL_MASK               0xFFUL
#define RF18_RFSI_MASK                  (RTW_BIT(18) | RTW_BIT(17))
#define RF18_RFSI_GE                    RTW_BIT(17)
#define RF18_RFSI_GT                    RTW_BIT(18)
#define RF18_BW_MASK                    (RTW_BIT(11) | RTW_BIT(10))
#define RF18_BW_20M                     (RTW_BIT(11) | RTW_BIT(10))
#define RF18_BW_40M                     RTW_BIT(11)
#define RF18_BW_80M                     RTW_BIT(10)

/* RTL8821C MAC init constants */
#define WLAN_SLOT_TIME                  0x09
#define WLAN_PIFS_TIME                  0x19
#define WLAN_SIFS_CCK_CONT_TX           0x0A
#define WLAN_SIFS_OFDM_CONT_TX          0x0E
#define WLAN_SIFS_CCK_TRX               0x10
#define WLAN_SIFS_OFDM_TRX              0x10
#define WLAN_VO_TXOP_LIMIT              0x186
#define WLAN_VI_TXOP_LIMIT              0x3BC
#define WLAN_RDG_NAV                    0x05
#define WLAN_TXOP_NAV                   0x1B
#define WLAN_CCK_RX_TSF                 0x30
#define WLAN_OFDM_RX_TSF                0x30
#define WLAN_TBTT_PROHIBIT              0x04
#define WLAN_TBTT_HOLD_TIME             0x064
#define WLAN_DRV_EARLY_INT              0x04
#define WLAN_BCN_DMA_TIME               0x02
#define WLAN_RX_FILTER0                 0xFFFF
#define WLAN_RX_FILTER1                 0x0FFF
#define WLAN_RX_FILTER2                 0xFFFF
#define WLAN_RCR_CFG                    0xE400220EUL
#define WLAN_RXPKT_MAX_SZ_512           (12288 >> 9)
#define WLAN_AMPDU_MAX_TIME             0x70
#define WLAN_RTS_LEN_TH                 0xFF
#define WLAN_RTS_TX_TIME_TH             0x08
#define WLAN_MAX_AGG_PKT_LIMIT          0x20
#define WLAN_RTS_MAX_AGG_PKT_LIMIT      0x20
#define FAST_EDCA_VO_TH                 0x06
#define FAST_EDCA_VI_TH                 0x06
#define FAST_EDCA_BE_TH                 0x06
#define FAST_EDCA_BK_TH                 0x06
#define WLAN_BAR_RETRY_LIMIT            0x01
#define WLAN_RA_TRY_RATE_AGG_LIMIT      0x08
#define WLAN_TX_FUNC_CFG1               0x30
#define WLAN_TX_FUNC_CFG2               0x30
#define WLAN_MAC_OPT_NORM_FUNC1         0x98
#define WLAN_MAC_OPT_FUNC2              0xB0810041UL
#define WLAN_PRE_TXCNT_TIME_TH          0x1E4
#define WLAN_SIFS_CFG                   (WLAN_SIFS_CCK_CONT_TX | \
                                         (WLAN_SIFS_OFDM_CONT_TX << BIT_SHIFT_SIFS_OFDM_CTX) | \
                                         (WLAN_SIFS_CCK_TRX << BIT_SHIFT_SIFS_CCK_TRX) | \
                                         (WLAN_SIFS_OFDM_TRX << BIT_SHIFT_SIFS_OFDM_TRX))
#define WLAN_TBTT_TIME                  (WLAN_TBTT_PROHIBIT | (WLAN_TBTT_HOLD_TIME << BIT_SHIFT_TBTT_HOLD_TIME_AP))
#define WLAN_NAV_CFG                    (WLAN_RDG_NAV | (WLAN_TXOP_NAV << 16))
#define WLAN_RX_TSF_CFG                 (WLAN_CCK_RX_TSF | (WLAN_OFDM_RX_TSF << 8))

/* DMA queue mapping */
#define RTW_DMA_MAPPING_EXTRA           0
#define RTW_DMA_MAPPING_LOW             1
#define RTW_DMA_MAPPING_NORMAL          2
#define RTW_DMA_MAPPING_HIGH            3
