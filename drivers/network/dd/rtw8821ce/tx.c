/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     802.11 frame transmission over PCIe TX rings
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 *              Copyright (c) 2018-2019 Realtek Corporation (BSD-3-Clause, see COPYING.rtw88)
 */

#include "rtw8821ce.h"
#include <rsna_ccmp.h>

#define NDEBUG
#include <debug.h>

static VOID
RtwComputeTxDescChecksum(
    _Inout_updates_bytes_(RTW_TX_PKT_DESC_SIZE) PUCHAR Desc)
{
    USHORT Sum = 0;
    const USHORT *Words = (const USHORT *)Desc;
    ULONG i;
    PRTW88_TX_DESC TxDesc = (PRTW88_TX_DESC)Desc;

    TxDesc->W7 &= ~0xFFFFUL;
    for (i = 0; i < 16; i++)
        Sum ^= Words[i];
    TxDesc->W7 |= Sum;
}

NTSTATUS
RtwTxFrame(
    _In_ PRTW_ADAPTER Adapter,
    _In_reads_bytes_(Length) const UCHAR *Frame,
    _In_ ULONG Length,
    _In_ BOOLEAN Management)
{
    RTW88_TX_DESC Desc;
    ULONG QueueIdx, Qsel;
    UCHAR Rate;
    BOOLEAN Group;
    NTSTATUS Status;

    if (Length < 10 || Length + RTW_TX_PKT_DESC_SIZE > RTW_TX_SLOT_BUF_SIZE || !Adapter->PowerOn)
        return STATUS_INVALID_PARAMETER;

    Group = (Frame[4] & 0x01) != 0;
    if (Management || Group)
        Rate = (Adapter->CurrentChannel > 14) ? RTW_RATE_OFDM6M : RTW_RATE_CCK1M;
    else
        Rate = RTW_RATE_OFDM24M;

    QueueIdx = Management ? RTW_TXQ_MGMT : RTW_TXQ_BE;
    Qsel = Management ? RTW_QSEL_MGMT : RTW_QSEL_BE;

    RtlZeroMemory(&Desc, sizeof(Desc));
    Desc.W0 = (Length & 0xFFFFUL) |
              ((ULONG)RTW_TX_PKT_DESC_SIZE << 16) |
              (Group ? RTW_BIT(24) : 0) |
              RTW_BIT(26);
    Desc.W1 = (Qsel << 8);
    Desc.W3 = RTW_BIT(8) | (Management ? RTW_BIT(10) : 0);
    Desc.W4 = (Rate & 0x7FUL);
    Desc.W8 = RTW_BIT(15);
    RtwComputeTxDescChecksum((PUCHAR)&Desc);

    ExAcquireFastMutex(&Adapter->TxLock);
    Status = RtwPciSubmitTx(Adapter, QueueIdx, (const UCHAR *)&Desc, sizeof(Desc), Frame, Length);
    ExReleaseFastMutex(&Adapter->TxLock);

    if (NT_SUCCESS(Status))
        Adapter->TxBytes += Length;

    return Status;
}

static VOID
RtwSoftwareEncrypt(
    _In_ PRTW_ADAPTER Adapter,
    _Inout_updates_bytes_(*Length + RSNA_CCMP_HDR_LEN + RSNA_CCMP_MIC_LEN) PUCHAR Frame,
    _Inout_ PULONG Length)
{
    ULONG HeaderLength, BodyLength;
    ULONGLONG Pn = 0;
    UCHAR Tk[16];
    BOOLEAN Valid;

    if ((Frame[0] & DOT11_FC0_TYPE_MASK) != DOT11_FC0_TYPE_DATA || (Frame[4] & 0x01))
        return;

    NdisAcquireSpinLock(&Adapter->Lock);
    Valid = Adapter->SoftwareCrypto && Adapter->PairwiseKeyValid;
    if (Valid)
    {
        Pn = ++Adapter->TxPn;
        RtlCopyMemory(Tk, Adapter->PairwiseKey, sizeof(Tk));
    }
    NdisReleaseSpinLock(&Adapter->Lock);
    if (!Valid)
        return;

    HeaderLength = RtwFrameHeaderLength(Frame, *Length);
    BodyLength = *Length - HeaderLength;
    Frame[1] |= DOT11_FC1_PROTECTED;
    if (RsnaCcmpEncrypt(Tk, Frame, HeaderLength, Pn, 0, Frame + HeaderLength, BodyLength, Frame + HeaderLength) == 0)
        *Length += RSNA_CCMP_HDR_LEN + RSNA_CCMP_MIC_LEN;
    else
        Frame[1] &= ~DOT11_FC1_PROTECTED;
    RtlSecureZeroMemory(Tk, sizeof(Tk));
}

NTSTATUS
RtwSendNetBuffer(
    _In_ PRTW_ADAPTER Adapter,
    _In_ PNET_BUFFER NetBuffer,
    _In_ BOOLEAN Exempt)
{
    UCHAR Frame[RTW_MAX_80211_FRAME + RSNA_CCMP_HDR_LEN + RSNA_CCMP_MIC_LEN];
    ULONG DataLength = NET_BUFFER_DATA_LENGTH(NetBuffer);
    ULONG Remaining = DataLength;
    ULONG Offset = NET_BUFFER_CURRENT_MDL_OFFSET(NetBuffer);
    PMDL Mdl = NET_BUFFER_CURRENT_MDL(NetBuffer);
    PUCHAR Dst = Frame;
    PUCHAR Src;
    ULONG Chunk;

    if (DataLength < DOT11_HEADER_LENGTH || DataLength > RTW_MAX_80211_FRAME)
        return STATUS_INVALID_BUFFER_SIZE;

    while (Mdl && Remaining > 0)
    {
        Src = MmGetSystemAddressForMdlSafe(Mdl, NormalPagePriority);
        if (!Src)
            return STATUS_INSUFFICIENT_RESOURCES;

        Chunk = MmGetMdlByteCount(Mdl) - Offset;
        if (Chunk > Remaining)
            Chunk = Remaining;

        RtlCopyMemory(Dst, Src + Offset, Chunk);
        Dst += Chunk;
        Remaining -= Chunk;
        Offset = 0;
        Mdl = Mdl->Next;
    }

    if (Remaining != 0)
        return STATUS_INVALID_BUFFER_SIZE;

    if (!Exempt)
        RtwSoftwareEncrypt(Adapter, Frame, &DataLength);

    return RtwTxFrame(Adapter, Frame, DataLength, FALSE);
}
