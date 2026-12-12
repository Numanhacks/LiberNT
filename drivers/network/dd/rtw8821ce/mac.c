/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     RTL8821C power sequencing, efuse reading and MAC initialization
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 *              Copyright (c) 2018-2019 Realtek Corporation (BSD-3-Clause, see COPYING.rtw88)
 */

#include "rtw8821ce.h"

#define NDEBUG
#include <debug.h>

#define RTW_PWR_POLLING_CNT             2000

static VOID
RtwDelayMs(
    _In_ ULONG Milliseconds)
{
    LARGE_INTEGER Interval;

    Interval.QuadPart = -(LONGLONG)Milliseconds * 10000LL;
    KeDelayExecutionThread(KernelMode, FALSE, &Interval);
}

static UCHAR
RtwCutVersionToMask(
    _In_ UCHAR Cut)
{
    if (Cut >= 7)
        return RTW_PWR_CUT_ALL_MSK;

    return (UCHAR)(1U << (Cut + 1));
}

static BOOLEAN
RtwPollReg8(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Addr,
    _In_ UCHAR Mask,
    _In_ UCHAR Target)
{
    ULONG i;

    Target &= Mask;
    for (i = 0; i < RTW_PWR_POLLING_CNT; i++)
    {
        if ((RtwRead8(Adapter, Addr) & Mask) == Target)
            return TRUE;
        KeStallExecutionProcessor(50);
    }

    return FALSE;
}

static NTSTATUS
RtwRunPowerSeq(
    _In_ PRTW_ADAPTER Adapter,
    _In_ const RTW_PWR_SEQ_CMD *Seq)
{
    const RTW_PWR_SEQ_CMD *Cmd;
    UCHAR CutMask = RtwCutVersionToMask(Adapter->CutVersion);
    UCHAR Val;

    for (Cmd = Seq; Cmd->Cmd != RTW_PWR_CMD_END; Cmd++)
    {
        if (!(Cmd->IntfMask & RTW_PWR_INTF_PCI_MSK) || !(Cmd->CutMask & CutMask))
            continue;

        switch (Cmd->Cmd)
        {
            case RTW_PWR_CMD_WRITE:
                Val = RtwRead8(Adapter, Cmd->Offset);
                Val &= (UCHAR)~Cmd->Mask;
                Val |= (UCHAR)(Cmd->Value & Cmd->Mask);
                RtwWrite8(Adapter, Cmd->Offset, Val);
                break;

            case RTW_PWR_CMD_POLLING:
                if (!RtwPollReg8(Adapter, Cmd->Offset, Cmd->Mask, Cmd->Value))
                {
                    Val = RtwRead8(Adapter, REG_SYS_PW_CTRL);
                    RtwWrite8(Adapter, REG_SYS_PW_CTRL, (UCHAR)(Val | BIT_PFM_WOWL));
                    RtwWrite8(Adapter, REG_SYS_PW_CTRL, (UCHAR)(Val & ~BIT_PFM_WOWL));
                    if (!RtwPollReg8(Adapter, Cmd->Offset, Cmd->Mask, Cmd->Value))
                    {
                        DPRINT1("RTW8821CE: power poll failed reg=0x%x mask=0x%x val=0x%x\n",
                                Cmd->Offset, Cmd->Mask, Cmd->Value);
                        return STATUS_IO_TIMEOUT;
                    }
                }
                break;

            case RTW_PWR_CMD_DELAY:
                if (Cmd->Value == RTW_PWR_DELAY_US)
                    KeStallExecutionProcessor(Cmd->Offset);
                else
                    RtwDelayMs(Cmd->Offset);
                break;

            case RTW_PWR_CMD_READ:
                break;

            default:
                return STATUS_INVALID_PARAMETER;
        }
    }

    return STATUS_SUCCESS;
}

static VOID
RtwMacPreSystemCfg(
    _In_ PRTW_ADAPTER Adapter)
{
    RtwWrite8(Adapter, REG_RSV_CTRL, 0);
    RtwWrite32Set(Adapter, REG_HCI_OPT_CTRL, BIT_USB_SUS_DIS);

    RtwWrite32Set(Adapter, REG_PAD_CTRL1, BIT_PAPE_WLBT_SEL | BIT_LNAON_WLBT_SEL);
    RtwWrite32Clr(Adapter, REG_LED_CFG, BIT_PAPE_SEL_EN | BIT_LNAON_SEL_EN);
    RtwWrite32Set(Adapter, REG_GPIO_MUXCFG, BIT_WLRFE_4_5_EN);

    RtwWrite8Clr(Adapter, REG_SYS_FUNC_EN, BIT_FEN_BB_RSTB | BIT_FEN_BB_GLB_RST);
    RtwWrite8Clr(Adapter, REG_RF_CTRL, BIT_RF_SDM_RSTB | BIT_RF_RSTB | BIT_RF_EN);
    RtwWrite32Clr(Adapter, REG_WLRF1, BIT_WLRF1_BBRF_EN);
}

static NTSTATUS
RtwPowerSwitch(
    _In_ PRTW_ADAPTER Adapter,
    _In_ BOOLEAN PowerOn)
{
    UCHAR Rpwm;
    BOOLEAN CurPwr;
    NTSTATUS Status;

    if (RtwRead16(Adapter, REG_MCUFW_CTRL) == FW_READY)
    {
        Rpwm = RtwRead8(Adapter, REG_RPWM_PCIE);
        Rpwm = (UCHAR)((Rpwm ^ BIT_RPWM_TOGGLE) & BIT_RPWM_TOGGLE);
        RtwWrite8(Adapter, REG_RPWM_PCIE, Rpwm);
    }

    CurPwr = (RtwRead8(Adapter, REG_CR) != 0xEA);
    if (PowerOn == CurPwr)
        return STATUS_ALREADY_COMMITTED;

    if (!PowerOn)
        Adapter->PowerOn = FALSE;

    if (PowerOn)
    {
        Status = RtwRunPowerSeq(Adapter, Rtw8821cPwrDisToEmu);
        if (NT_SUCCESS(Status))
            Status = RtwRunPowerSeq(Adapter, Rtw8821cPwrEmuToAct);
    }
    else
    {
        Status = RtwRunPowerSeq(Adapter, Rtw8821cPwrActToEmu);
        if (NT_SUCCESS(Status))
            Status = RtwRunPowerSeq(Adapter, Rtw8821cPwrEmuToDis);
    }

    if (NT_SUCCESS(Status) && PowerOn)
        Adapter->PowerOn = TRUE;

    return Status;
}

NTSTATUS
RtwMacPowerOn(
    _In_ PRTW_ADAPTER Adapter)
{
    NTSTATUS Status;
    ULONG Val, Tmp;
    UCHAR Val8;

    Adapter->CutVersion = (UCHAR)((RtwRead32(Adapter, REG_SYS_CFG1) & BIT_MASK_CHIP_VER) >> BIT_SHIFT_CHIP_VER);
    DPRINT1("RTW8821CE: chip cut version %u\n", Adapter->CutVersion);

    RtwMacPreSystemCfg(Adapter);

    Status = RtwPowerSwitch(Adapter, TRUE);
    if (Status == STATUS_ALREADY_COMMITTED)
    {
        RtwPowerSwitch(Adapter, FALSE);
        RtwMacPreSystemCfg(Adapter);
        Status = RtwPowerSwitch(Adapter, TRUE);
    }
    if (!NT_SUCCESS(Status))
        return Status;

    Val = RtwRead32(Adapter, REG_CPU_DMEM_CON);
    Val |= BIT_WL_PLATFORM_RST | BIT_DDMA_EN;
    RtwWrite32(Adapter, REG_CPU_DMEM_CON, Val);

    RtwWrite8Set(Adapter, REG_SYS_FUNC_EN + 1, 0xD8);
    Val8 = (UCHAR)((RtwRead8(Adapter, REG_CR_EXT + 3) & 0xF0) | 0x0C);
    RtwWrite8(Adapter, REG_CR_EXT + 3, Val8);

    Tmp = RtwRead32(Adapter, REG_MCUFW_CTRL);
    if (Tmp & BIT_BOOT_FSPI_EN)
    {
        RtwWrite32(Adapter, REG_MCUFW_CTRL, Tmp & ~BIT_BOOT_FSPI_EN);
        RtwWrite32Clr(Adapter, REG_GPIO_MUXCFG, BIT_FSPI_EN);
    }

    return STATUS_SUCCESS;
}

VOID
RtwMacPowerOff(
    _In_ PRTW_ADAPTER Adapter)
{
    RtwPowerSwitch(Adapter, FALSE);
}

NTSTATUS
RtwReadEfuse(
    _In_ PRTW_ADAPTER Adapter)
{
    UCHAR PhyMap[RTW_EFUSE_PHYSICAL_SIZE];
    UCHAR LogMap[RTW_EFUSE_LOGICAL_SIZE];
    ULONG Addr, Cnt, EfuseCtl;
    ULONG PhyIdx, LogIdx, Limit = RTW_EFUSE_PHYSICAL_SIZE - RTW_EFUSE_PROTECT_SIZE;
    UCHAR Hdr1, Hdr2, BlkIdx, WordEn;
    ULONG i;

    RtwWrite8(Adapter, REG_EFUSE_ACCESS, EFUSE_ACCESS_ON);
    RtwWrite32Mask(Adapter, REG_LDO_EFUSE_CTRL, BIT_MASK_EFUSE_BANK_SEL, 0);
    RtwWrite8Clr(Adapter, REG_LDO_EFUSE_CTRL + 3, (UCHAR)RTW_BIT(7));

    EfuseCtl = RtwRead32(Adapter, REG_EFUSE_CTRL);
    for (Addr = 0; Addr < RTW_EFUSE_PHYSICAL_SIZE; Addr++)
    {
        EfuseCtl &= ~(BIT_MASK_EF_DATA | BITS_EF_ADDR);
        EfuseCtl |= (Addr & BIT_MASK_EF_ADDR) << BIT_SHIFT_EF_ADDR;
        RtwWrite32(Adapter, REG_EFUSE_CTRL, EfuseCtl & ~BIT_EF_FLAG);

        for (Cnt = 0; Cnt < 100000; Cnt++)
        {
            KeStallExecutionProcessor(1);
            EfuseCtl = RtwRead32(Adapter, REG_EFUSE_CTRL);
            if (EfuseCtl & BIT_EF_FLAG)
                break;
        }
        if (!(EfuseCtl & BIT_EF_FLAG))
        {
            RtwWrite8(Adapter, REG_EFUSE_ACCESS, EFUSE_ACCESS_OFF);
            return STATUS_IO_TIMEOUT;
        }
        PhyMap[Addr] = (UCHAR)(EfuseCtl & BIT_MASK_EF_DATA);
    }
    RtwWrite8(Adapter, REG_EFUSE_ACCESS, EFUSE_ACCESS_OFF);

    RtlFillMemory(LogMap, sizeof(LogMap), 0xFF);
    for (PhyIdx = 0; PhyIdx < Limit; )
    {
        Hdr1 = PhyMap[PhyIdx];
        Hdr2 = (PhyIdx + 1 < Limit) ? PhyMap[PhyIdx + 1] : 0xFF;
        if (Hdr1 == 0xFF || (((Hdr1 & 0x1F) == 0x0F) && Hdr2 == 0xFF))
            break;

        if ((Hdr1 & 0x1F) == 0x0F)
        {
            BlkIdx = (UCHAR)(((Hdr2 & 0xF0) >> 1) | ((Hdr1 >> 5) & 0x07));
            WordEn = (UCHAR)(Hdr2 & 0x0F);
            PhyIdx += 2;
        }
        else
        {
            BlkIdx = (UCHAR)((Hdr1 & 0xF0) >> 4);
            WordEn = (UCHAR)(Hdr1 & 0x0F);
            PhyIdx += 1;
        }

        for (i = 0; i < 4; i++)
        {
            if (WordEn & (1U << i))
                continue;

            LogIdx = ((ULONG)BlkIdx << 3) + (i << 1);
            if (PhyIdx + 2 > Limit || LogIdx + 2 > RTW_EFUSE_LOGICAL_SIZE)
                break;

            LogMap[LogIdx] = PhyMap[PhyIdx];
            LogMap[LogIdx + 1] = PhyMap[PhyIdx + 1];
            PhyIdx += 2;
        }
    }

    RtlCopyMemory(Adapter->PermanentAddress, LogMap + RTW_EFUSE_PCIE_MAC_OFFSET, RTW_ADDRESS_LENGTH);
    if ((Adapter->PermanentAddress[0] & 1) ||
        (Adapter->PermanentAddress[0] == 0 && Adapter->PermanentAddress[1] == 0 &&
         Adapter->PermanentAddress[2] == 0 && Adapter->PermanentAddress[3] == 0 &&
         Adapter->PermanentAddress[4] == 0 && Adapter->PermanentAddress[5] == 0))
    {
        Adapter->PermanentAddress[0] = 0x02;
        Adapter->PermanentAddress[1] = 0x00;
        Adapter->PermanentAddress[2] = 0x88;
        Adapter->PermanentAddress[3] = 0x21;
        Adapter->PermanentAddress[4] = 0xCE;
        Adapter->PermanentAddress[5] = 0x01;
    }
    RtlCopyMemory(Adapter->CurrentAddress, Adapter->PermanentAddress, RTW_ADDRESS_LENGTH);

    Adapter->RfeOption = LogMap[RTW_EFUSE_RFE_OFFSET] & 0x1F;
    Adapter->CrystalCap = LogMap[RTW_EFUSE_XTAL_OFFSET];
    if (Adapter->CrystalCap == 0xFF)
        Adapter->CrystalCap = 0x20;
    Adapter->TxBbSwing2G = LogMap[RTW_EFUSE_TX_BBSWING_2G_OFFSET];
    Adapter->TxBbSwing5G = LogMap[RTW_EFUSE_TX_BBSWING_5G_OFFSET];

    switch (Adapter->RfeOption)
    {
        case 0x2:
        case 0x4:
        case 0x7:
        case 0xA:
        case 0xC:
        case 0xF:
            Adapter->RfeBtg = TRUE;
            break;
        default:
            Adapter->RfeBtg = FALSE;
            break;
    }

    DPRINT1("RTW8821CE: MAC %02x:%02x:%02x:%02x:%02x:%02x RFE=0x%x BTG=%u XTAL=0x%x\n",
            Adapter->PermanentAddress[0], Adapter->PermanentAddress[1],
            Adapter->PermanentAddress[2], Adapter->PermanentAddress[3],
            Adapter->PermanentAddress[4], Adapter->PermanentAddress[5],
            Adapter->RfeOption, Adapter->RfeBtg, Adapter->CrystalCap);

    return STATUS_SUCCESS;
}

static NTSTATUS
RtwInitLltAndFifo(
    _In_ PRTW_ADAPTER Adapter)
{
    ULONG i, Val32;
    USHORT RsvdBoundary = (65536 >> 7) - 30;
    USHORT PubqNum = (USHORT)(RsvdBoundary - 16 - 16 - 16 - 14 - 1);

    RtwWrite16(Adapter, REG_TXDMA_PQ_MAP,
               (USHORT)((RTW_DMA_MAPPING_NORMAL << 4) |
                        (RTW_DMA_MAPPING_NORMAL << 6) |
                        (RTW_DMA_MAPPING_LOW << 8) |
                        (RTW_DMA_MAPPING_LOW << 10) |
                        (RTW_DMA_MAPPING_EXTRA << 12) |
                        (RTW_DMA_MAPPING_HIGH << 14)));

    RtwWrite8(Adapter, REG_CR, 0);
    RtwWrite8(Adapter, REG_CR, (UCHAR)MAC_TRX_ENABLE);
    RtwWrite32(Adapter, REG_H2CQ_CSR, BIT_H2CQ_FULL);

    RtwWrite16(Adapter, REG_FIFOPAGE_INFO_1, 16);
    RtwWrite16(Adapter, REG_FIFOPAGE_INFO_2, 16);
    RtwWrite16(Adapter, REG_FIFOPAGE_INFO_3, 16);
    RtwWrite16(Adapter, REG_FIFOPAGE_INFO_4, 14);
    RtwWrite16(Adapter, REG_FIFOPAGE_INFO_5, PubqNum);
    RtwWrite32Set(Adapter, REG_RQPN_CTRL_2, BIT_LD_RQPN);

    RtwWrite16(Adapter, REG_FIFOPAGE_CTRL_2, RsvdBoundary);
    RtwWrite8Set(Adapter, REG_FWHW_TXQ_CTRL + 2, (UCHAR)(BIT_EN_WR_FREE_TAIL >> 16));

    RtwWrite16(Adapter, REG_BCNQ_BDNY_V1, RsvdBoundary);
    RtwWrite16(Adapter, REG_FIFOPAGE_CTRL_2 + 2, RsvdBoundary);
    RtwWrite16(Adapter, REG_BCNQ1_BDNY_V1, RsvdBoundary);
    RtwWrite32(Adapter, REG_RXFF_BNDY, 16384 - 256 - 1);

    RtwWrite8Set(Adapter, REG_AUTO_LLT_V1, BIT_AUTO_INIT_LLT_V1);
    for (i = 0; i < 2000; i++)
    {
        Val32 = RtwRead32(Adapter, REG_AUTO_LLT_V1);
        if (!(Val32 & BIT_AUTO_INIT_LLT_V1))
        {
            RtwWrite8(Adapter, REG_CR + 3, 0);
            RtwWrite16(Adapter, REG_CR, (USHORT)(MAC_TRX_ENABLE | BIT_ENSEC | BIT_CALTMR_EN));
            return STATUS_SUCCESS;
        }
        KeStallExecutionProcessor(50);
    }

    DPRINT1("RTW8821CE: LLT init timed out\n");
    return STATUS_IO_TIMEOUT;
}

NTSTATUS
RtwMacInit(
    _In_ PRTW_ADAPTER Adapter)
{
    NTSTATUS Status;
    ULONG Value32;
    USHORT PreTxcnt;

    RtwWrite16(Adapter, REG_CR,
               BIT_HCI_TXDMA_EN | BIT_HCI_RXDMA_EN | BIT_TXDMA_EN | BIT_RXDMA_EN |
               BIT_PROTOCOL_EN | BIT_SCHEDULE_EN | BIT_MACTXEN | BIT_MACRXEN |
               BIT_ENSEC | BIT_CALTMR_EN);

    Status = RtwInitLltAndFifo(Adapter);
    if (!NT_SUCCESS(Status))
        return Status;

    RtwWrite8(Adapter, REG_AMPDU_MAX_TIME_V1, WLAN_AMPDU_MAX_TIME);
    RtwWrite8Set(Adapter, REG_TX_HANG_CTRL, BIT_EN_EOF_V1);
    PreTxcnt = WLAN_PRE_TXCNT_TIME_TH | BIT_EN_PRECNT;
    RtwWrite8(Adapter, REG_PRECNT_CTRL, (UCHAR)(PreTxcnt & 0xFF));
    RtwWrite8(Adapter, REG_PRECNT_CTRL + 1, (UCHAR)(PreTxcnt >> 8));
    Value32 = WLAN_RTS_LEN_TH | (WLAN_RTS_TX_TIME_TH << 8) |
              (WLAN_MAX_AGG_PKT_LIMIT << 16) |
              (WLAN_RTS_MAX_AGG_PKT_LIMIT << 24);
    RtwWrite32(Adapter, REG_PROT_MODE_CTRL, Value32);
    RtwWrite16(Adapter, REG_BAR_MODE_CTRL + 2,
               (USHORT)(WLAN_BAR_RETRY_LIMIT | (WLAN_RA_TRY_RATE_AGG_LIMIT << 8)));
    RtwWrite8(Adapter, REG_FAST_EDCA_VOVI_SETTING, FAST_EDCA_VO_TH);
    RtwWrite8(Adapter, REG_FAST_EDCA_VOVI_SETTING + 2, FAST_EDCA_VI_TH);
    RtwWrite8(Adapter, REG_FAST_EDCA_BEBK_SETTING, FAST_EDCA_BE_TH);
    RtwWrite8(Adapter, REG_FAST_EDCA_BEBK_SETTING + 2, FAST_EDCA_BK_TH);
    RtwWrite8Set(Adapter, REG_INIRTS_RATE_SEL, (UCHAR)RTW_BIT(5));

    RtwWrite8Clr(Adapter, REG_TIMER0_SRC_SEL, (UCHAR)BIT_TSFT_SEL_TIMER0);
    RtwWrite16(Adapter, REG_TXPAUSE, 0);
    RtwWrite8(Adapter, REG_SLOT, WLAN_SLOT_TIME);
    RtwWrite8(Adapter, REG_PIFS, WLAN_PIFS_TIME);
    RtwWrite32(Adapter, REG_SIFS, WLAN_SIFS_CFG);
    RtwWrite16(Adapter, REG_EDCA_VO_PARAM + 2, WLAN_VO_TXOP_LIMIT);
    RtwWrite16(Adapter, REG_EDCA_VI_PARAM + 2, WLAN_VI_TXOP_LIMIT);
    RtwWrite32(Adapter, REG_RD_NAV_NXT, WLAN_NAV_CFG);
    RtwWrite16(Adapter, REG_RXTSF_OFFSET_CCK, WLAN_RX_TSF_CFG);

    RtwWrite8Set(Adapter, REG_BCN_CTRL, BIT_EN_BCN_FUNCTION);
    RtwWrite32(Adapter, REG_TBTT_PROHIBIT, WLAN_TBTT_TIME);
    RtwWrite8(Adapter, REG_DRVERLYINT, WLAN_DRV_EARLY_INT);
    RtwWrite8(Adapter, REG_BCNDMATIM, WLAN_BCN_DMA_TIME);
    RtwWrite8Clr(Adapter, REG_TX_PTCL_CTRL + 1, (UCHAR)(BIT_SIFS_BK_EN >> 8));

    RtwWrite16(Adapter, REG_RXFLTMAP0, WLAN_RX_FILTER0);
    RtwWrite16(Adapter, REG_RXFLTMAP1, WLAN_RX_FILTER1);
    RtwWrite16(Adapter, REG_RXFLTMAP2, WLAN_RX_FILTER2);
    RtwWrite32(Adapter, REG_RCR, WLAN_RCR_CFG | BIT_RCR_APM | BIT_RCR_AM | BIT_RCR_AB | BIT_RCR_AMF | BIT_RCR_ADF);
    RtwWrite8(Adapter, REG_RX_PKT_LIMIT, WLAN_RXPKT_MAX_SZ_512);
    RtwWrite8(Adapter, REG_TCR + 2, WLAN_TX_FUNC_CFG2);
    RtwWrite8(Adapter, REG_TCR + 1, WLAN_TX_FUNC_CFG1);
    RtwWrite8(Adapter, REG_ACKTO_CCK, 0x40);
    RtwWrite8Set(Adapter, REG_WMAC_TRXPTCL_CTL_H, (UCHAR)RTW_BIT(1));
    RtwWrite8Set(Adapter, REG_SND_PTCL_CTRL, BIT_DIS_CHK_VHTSIGB_CRC);
    RtwWrite32(Adapter, REG_WMAC_OPTION_FUNCTION + 8, WLAN_MAC_OPT_FUNC2);
    RtwWrite8(Adapter, REG_WMAC_OPTION_FUNCTION + 4, WLAN_MAC_OPT_NORM_FUNC1);

    RtwSetMacAddress(Adapter, Adapter->CurrentAddress);
    RtwWrite32(Adapter, REG_MAR, 0xFFFFFFFFUL);
    RtwWrite32(Adapter, REG_MAR + 4, 0xFFFFFFFFUL);

    return STATUS_SUCCESS;
}

VOID
RtwSetMacAddress(
    _In_ PRTW_ADAPTER Adapter,
    _In_reads_bytes_(6) const UCHAR *Addr)
{
    ULONG i;

    for (i = 0; i < RTW_ADDRESS_LENGTH; i++)
        RtwWrite8(Adapter, REG_MACID + i, Addr[i]);
}

VOID
RtwSetBssid(
    _In_ PRTW_ADAPTER Adapter,
    _In_reads_bytes_(6) const UCHAR *Bssid)
{
    ULONG i;

    for (i = 0; i < RTW_ADDRESS_LENGTH; i++)
        RtwWrite8(Adapter, REG_BSSID + i, Bssid[i]);
}
