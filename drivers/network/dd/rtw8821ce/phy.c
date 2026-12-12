/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     RTL8821C baseband, RF initialization and channel switching
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 *              Copyright (c) 2018-2019 Realtek Corporation (BSD-3-Clause, see COPYING.rtw88)
 */

#include "rtw8821ce.h"

#define NDEBUG
#include <debug.h>

#define RTW_RF_SWITCH_BTG               0
#define RTW_RF_SWITCH_WLG               1
#define RTW_RF_SWITCH_WLA               2

static ULONG
RtwBitShiftLocal(
    _In_ ULONG Mask)
{
    ULONG Shift = 0;

    if (!Mask)
        return 0;

    while ((Mask & 1UL) == 0)
    {
        Mask >>= 1;
        Shift++;
    }

    return Shift;
}

ULONG
RtwReadRf(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Addr,
    _In_ ULONG Mask)
{
    ULONG DirectAddr = REG_RF_BASE_A + ((Addr & 0xFF) << 2);
    ULONG Val = RtwRead32(Adapter, DirectAddr);

    if (Mask == RFREG_MASK || Mask == MASKDWORD)
        return Val & RFREG_MASK;

    return (Val & Mask) >> RtwBitShiftLocal(Mask);
}

VOID
RtwWriteRf(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Addr,
    _In_ ULONG Mask,
    _In_ ULONG Data)
{
    ULONG Orig, NewVal;

    if (Mask == RFREG_MASK || Mask == MASKDWORD)
    {
        NewVal = Data & RFREG_MASK;
    }
    else
    {
        Orig = RtwReadRf(Adapter, Addr, RFREG_MASK);
        NewVal = (Orig & ~Mask) | ((Data << RtwBitShiftLocal(Mask)) & Mask);
    }

    RtwWrite32(Adapter, REG_RF_SIPI_A, ((Addr & 0xFF) << 20) | (NewVal & RFREG_MASK));
    KeStallExecutionProcessor(13);
}

static BOOLEAN
RtwCheckCond(
    _In_ PRTW_ADAPTER Adapter,
    _In_ ULONG Cond)
{
    UCHAR Rfe = (UCHAR)(Cond & 0xFF);
    UCHAR Intf = (UCHAR)((Cond >> 8) & 0x03);
    UCHAR Cut = (UCHAR)((Cond >> 20) & 0x0F);

    if (Cut != 0 && Cut != 0x0F && Cut != Adapter->CutVersion)
        return FALSE;

    if (Intf != 0 && Intf != 3)
        return FALSE;

    if (Rfe != Adapter->RfeOption)
        return FALSE;

    return TRUE;
}

static VOID
RtwLoadRegTable(
    _In_ PRTW_ADAPTER Adapter,
    _In_reads_(Count) const ULONG *Table,
    _In_ ULONG Count,
    _In_ ULONG Mode)
{
    ULONG i = 0;
    BOOLEAN Matched = TRUE;
    BOOLEAN IsBranch = FALSE;

    while (i + 1 < Count)
    {
        ULONG Addr = Table[i];
        ULONG Data = Table[i + 1];

        if ((Addr & 0xF0000000UL) == 0x80000000UL)
        {
            Matched = RtwCheckCond(Adapter, Addr);
            IsBranch = Matched;
            i += 4;
            continue;
        }
        if ((Addr & 0xF0000000UL) == 0x90000000UL)
        {
            if (IsBranch)
                Matched = FALSE;
            else
            {
                Matched = RtwCheckCond(Adapter, Addr);
                if (Matched)
                    IsBranch = TRUE;
            }
            i += 4;
            continue;
        }
        if ((Addr & 0xF0000000UL) == 0xA0000000UL)
        {
            Matched = !IsBranch;
            i += 2;
            continue;
        }
        if ((Addr & 0xF0000000UL) == 0xB0000000UL)
        {
            Matched = TRUE;
            IsBranch = FALSE;
            i += 2;
            continue;
        }
        if ((Addr & 0xF0000000UL) == 0xC0000000UL)
        {
            i += 2;
            continue;
        }

        if (Matched)
        {
            if (Addr == 0xFFFF || Addr == 0xFE || Addr == 0xFD || Addr == 0xFC)
            {
                if (Addr == 0xFE)
                    KeStallExecutionProcessor(50000);
                else if (Addr == 0xFD)
                    KeStallExecutionProcessor(5000);
                else if (Addr == 0xFC)
                    KeStallExecutionProcessor(1000);
            }
            else if (Mode == 0)
            {
                RtwWrite8(Adapter, Addr, (UCHAR)Data);
            }
            else if (Mode == 1)
            {
                RtwWrite32(Adapter, Addr, Data);
            }
            else
            {
                RtwWriteRf(Adapter, Addr, RFREG_MASK, Data);
            }
        }

        i += 2;
    }
}

static VOID
RtwSwitchRfSet(
    _In_ PRTW_ADAPTER Adapter,
    _In_ UCHAR RfSet)
{
    ULONG Reg;

    RtwWrite32Set(Adapter, REG_DMEM_CTRL, BIT_WL_RST);
    RtwWrite32Set(Adapter, REG_SYS_CTRL, BIT_FEN_EN);

    Reg = RtwRead32(Adapter, REG_RFECTL);
    switch (RfSet)
    {
        case RTW_RF_SWITCH_BTG:
            Reg |= B_BTG_SWITCH;
            Reg &= ~(B_CTRL_SWITCH | B_WL_SWITCH | B_WLG_SWITCH | B_WLA_SWITCH);
            RtwWrite32Mask(Adapter, REG_ENRXCCA, MASKBYTE2, BTG_CCA);
            RtwWrite32Mask(Adapter, REG_ENTXCCK, MASKLWORD, BTG_LNA);
            break;

        case RTW_RF_SWITCH_WLG:
            Reg |= B_WL_SWITCH | B_WLG_SWITCH;
            Reg &= ~(B_BTG_SWITCH | B_CTRL_SWITCH | B_WLA_SWITCH);
            RtwWrite32Mask(Adapter, REG_ENRXCCA, MASKBYTE2, WLG_CCA);
            RtwWrite32Mask(Adapter, REG_ENTXCCK, MASKLWORD, WLG_LNA);
            break;

        case RTW_RF_SWITCH_WLA:
        default:
            Reg |= B_WL_SWITCH | B_WLA_SWITCH;
            Reg &= ~(B_BTG_SWITCH | B_CTRL_SWITCH | B_WLG_SWITCH);
            break;
    }

    RtwWrite32(Adapter, REG_RFECTL, Reg);
}

NTSTATUS
RtwPhyInit(
    _In_ PRTW_ADAPTER Adapter)
{
    UCHAR Val, Xtal;

    RtwLoadRegTable(Adapter, Rtw8821cMacTable, Rtw8821cMacTableCount, 0);

    Val = RtwRead8(Adapter, REG_SYS_FUNC_EN);
    Val |= BIT_FEN_PCIEA;
    RtwWrite8(Adapter, REG_SYS_FUNC_EN, Val);

    Val |= BIT_FEN_BB_RSTB | BIT_FEN_BB_GLB_RST;
    RtwWrite8(Adapter, REG_SYS_FUNC_EN, Val);
    Val &= (UCHAR)~(BIT_FEN_BB_RSTB | BIT_FEN_BB_GLB_RST);
    RtwWrite8(Adapter, REG_SYS_FUNC_EN, Val);
    Val |= BIT_FEN_BB_RSTB | BIT_FEN_BB_GLB_RST;
    RtwWrite8(Adapter, REG_SYS_FUNC_EN, Val);

    RtwWrite8(Adapter, REG_RF_CTRL, BIT_RF_EN | BIT_RF_RSTB | BIT_RF_SDM_RSTB);
    KeStallExecutionProcessor(15);
    RtwWrite8(Adapter, REG_WLRF1 + 3, BIT_RF_EN | BIT_RF_RSTB | BIT_RF_SDM_RSTB);
    KeStallExecutionProcessor(15);

    RtwWrite32Clr(Adapter, REG_RXPSEL, BIT_RX_PSEL_RST);

    RtwLoadRegTable(Adapter, Rtw8821cBbTable, Rtw8821cBbTableCount, 1);
    if (Adapter->RfeOption == 2 || Adapter->RfeOption == 4)
        RtwLoadRegTable(Adapter, Rtw8821cAgcBtgType2Table, Rtw8821cAgcBtgType2TableCount, 1);
    else
        RtwLoadRegTable(Adapter, Rtw8821cAgcTable, Rtw8821cAgcTableCount, 1);
    RtwLoadRegTable(Adapter, Rtw8821cRfATable, Rtw8821cRfATableCount, 2);

    Xtal = Adapter->CrystalCap & 0x3F;
    RtwWrite32Mask(Adapter, REG_AFE_XTAL_CTRL, 0x7E000000UL, Xtal);
    RtwWrite32Mask(Adapter, REG_AFE_PLL_CTRL, 0x7EUL, Xtal);
    RtwWrite32Mask(Adapter, REG_CCK0_FAREPORT, RTW_BIT(18) | RTW_BIT(22), 0);

    RtwWrite32Set(Adapter, REG_RXPSEL, BIT_RX_PSEL_RST);
    Adapter->ChParam[0] = RtwRead32(Adapter, REG_TXSF2);
    Adapter->ChParam[1] = RtwRead32(Adapter, REG_TXSF6);
    Adapter->ChParam[2] = RtwRead32(Adapter, REG_TXFILTER);

    RtwWrite32(Adapter, 0x1C94, 0xAFFFAFFFUL);
    RtwSetChannel(Adapter, 1, RTW_BW_20M);
    return STATUS_SUCCESS;
}

VOID
RtwSetChannel(
    _In_ PRTW_ADAPTER Adapter,
    _In_ UCHAR Channel,
    _In_ UCHAR Bandwidth)
{
    ULONG Val32, RfReg18;
    UCHAR Val8;
    static const ULONG SwingMap[4] = { 0x200, 0x16A, 0x101, 0x0B6 };
    UCHAR Swing;

    if (!Adapter->PowerOn)
        return;

    if (Channel <= 14)
    {
        RtwWrite32Mask(Adapter, REG_RXPSEL, RTW_BIT(28), 0x1);
        RtwWrite32Mask(Adapter, REG_CCK_CHECK, RTW_BIT(7), 0x0);
        RtwWrite32Mask(Adapter, REG_ENTXCCK, RTW_BIT(18), 0x0);
        RtwWrite32Mask(Adapter, REG_RXCCAMSK, 0x0000FC00UL, 15);
        RtwWrite32Mask(Adapter, REG_TXSCALE_A, 0xF00UL, 0x0);
        RtwWrite32Mask(Adapter, REG_CLKTRK, 0x1FFE0000UL, 0x96A);

        if (Channel == 14)
        {
            RtwWrite32(Adapter, REG_TXSF2, 0x0000B81CUL);
            RtwWrite32Mask(Adapter, REG_TXSF6, MASKLWORD, 0x0000);
            RtwWrite32(Adapter, REG_TXFILTER, 0x00003667UL);
        }
        else
        {
            RtwWrite32(Adapter, REG_TXSF2, Adapter->ChParam[0]);
            RtwWrite32Mask(Adapter, REG_TXSF6, MASKLWORD, Adapter->ChParam[1] & MASKLWORD);
            RtwWrite32(Adapter, REG_TXFILTER, Adapter->ChParam[2]);
        }
    }
    else
    {
        RtwWrite32Mask(Adapter, REG_ENTXCCK, RTW_BIT(18), 0x1);
        RtwWrite32Mask(Adapter, REG_CCK_CHECK, RTW_BIT(7), 0x1);
        RtwWrite32Mask(Adapter, REG_RXPSEL, RTW_BIT(28), 0x0);
        RtwWrite32Mask(Adapter, REG_RXCCAMSK, 0x0000FC00UL, 15);

        if (Channel <= 64)
            RtwWrite32Mask(Adapter, REG_TXSCALE_A, 0xF00UL, 0x1);
        else if (Channel <= 144)
            RtwWrite32Mask(Adapter, REG_TXSCALE_A, 0xF00UL, 0x2);
        else
            RtwWrite32Mask(Adapter, REG_TXSCALE_A, 0xF00UL, 0x3);

        if (Channel <= 48)
            RtwWrite32Mask(Adapter, REG_CLKTRK, 0x1FFE0000UL, 0x494);
        else if (Channel <= 64)
            RtwWrite32Mask(Adapter, REG_CLKTRK, 0x1FFE0000UL, 0x453);
        else if (Channel <= 116)
            RtwWrite32Mask(Adapter, REG_CLKTRK, 0x1FFE0000UL, 0x452);
        else
            RtwWrite32Mask(Adapter, REG_CLKTRK, 0x1FFE0000UL, 0x412);
    }

    Val32 = RtwRead32(Adapter, REG_ADCCLK);
    Val32 = (Val32 & 0xFFCFFC00UL) | 0x10010000UL;
    RtwWrite32(Adapter, REG_ADCCLK, Val32);
    RtwWrite32Mask(Adapter, REG_ADC160, RTW_BIT(30), 0x1);

    Swing = (Channel <= 14) ? Adapter->TxBbSwing2G : Adapter->TxBbSwing5G;
    if (Swing > 9)
        Swing = 0;
    RtwWrite32Mask(Adapter, REG_TXSCALE_A, 0xFFE00000UL, SwingMap[Swing / 3]);

    RtwWrite8(Adapter, REG_DATA_SC, 0);
    Val32 = RtwRead32(Adapter, REG_WMAC_TRXPTCL_CTL) & ~BIT_RFMOD;
    if (Bandwidth == RTW_BW_40M)
        Val32 |= BIT_RFMOD_40M;
    else if (Bandwidth == RTW_BW_80M)
        Val32 |= BIT_RFMOD_80M;
    RtwWrite32(Adapter, REG_WMAC_TRXPTCL_CTL, Val32);

    RtwWrite32Mask(Adapter, REG_AFE_CTRL1, BIT_MAC_CLK_SEL, MAC_CLK_HW_DEF_80M);
    RtwWrite8(Adapter, REG_USTIME_TSF, MAC_CLK_SPEED);
    RtwWrite8(Adapter, REG_USTIME_EDCA, MAC_CLK_SPEED);

    Val8 = RtwRead8(Adapter, REG_CCK_CHECK) & ~BIT_CHECK_CCK_EN;
    if (Channel > 14)
        Val8 |= BIT_CHECK_CCK_EN;
    RtwWrite8(Adapter, REG_CCK_CHECK, Val8);

    RfReg18 = RtwReadRf(Adapter, 0x18, RFREG_MASK);
    RfReg18 &= ~(RF18_BAND_MASK | RF18_CHANNEL_MASK | RF18_RFSI_MASK | RF18_BW_MASK);
    RfReg18 |= (Channel <= 14 ? RF18_BAND_2G : RF18_BAND_5G);
    RfReg18 |= (Channel & RF18_CHANNEL_MASK);
    if (Channel >= 100 && Channel <= 140)
        RfReg18 |= RF18_RFSI_GE;
    else if (Channel > 140)
        RfReg18 |= RF18_RFSI_GT;
    RfReg18 |= RF18_BW_20M;

    if (Channel <= 14)
    {
        RtwSwitchRfSet(Adapter, Adapter->RfeBtg ? RTW_RF_SWITCH_BTG : RTW_RF_SWITCH_WLG);
        RtwWriteRf(Adapter, RF_LUTDBG, RTW_BIT(6), 0x1);
        RtwWriteRf(Adapter, 0x64, 0xF, 0xF);
    }
    else
    {
        RtwSwitchRfSet(Adapter, RTW_RF_SWITCH_WLA);
        RtwWriteRf(Adapter, RF_LUTDBG, RTW_BIT(6), 0x0);
    }

    RtwWriteRf(Adapter, 0x18, RFREG_MASK, RfReg18);
    RtwWriteRf(Adapter, RF_XTALX2, RTW_BIT(19), 0);
    RtwWriteRf(Adapter, RF_XTALX2, RTW_BIT(19), 1);

    RtwWrite32Mask(Adapter, REG_ACBB0, RTW_BIT(29) | RTW_BIT(28), 0x2);
    RtwWrite32Mask(Adapter, REG_ACBBRXFIR, RTW_BIT(29) | RTW_BIT(28), 0x2);
    RtwWrite32Mask(Adapter, REG_TXDFIR, RTW_BIT(31), 0x1);
    RtwWrite32Mask(Adapter, REG_CHFIR, RTW_BIT(31), 0x0);

    {
        ULONG RateOff;
        for (RateOff = 0; RateOff <= 0x50; RateOff += 4)
            RtwWrite32(Adapter, 0x1D00 + RateOff, 0x2A2A2A2AUL);
    }

    Adapter->CurrentChannel = Channel;
}
