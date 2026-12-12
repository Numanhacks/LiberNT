/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     PCIe receive path, RX descriptor parsing and NBL indication
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 *              Copyright (c) 2018-2019 Realtek Corporation (BSD-3-Clause, see COPYING.rtw88)
 */

#include "rtw8821ce.h"
#include <rsna_ccmp.h>

#define NDEBUG
#include <debug.h>

#define RTW_RX_CONTEXT_TAG              'X12R'

typedef struct _RTW_RX_PACKET
{
    DOT11_EXTSTA_RECV_CONTEXT Context;
    PMDL Mdl;
    ULONG Length;
    UCHAR Data[ANYSIZE_ARRAY];
} RTW_RX_PACKET, *PRTW_RX_PACKET;

static BOOLEAN
RtwSoftwareDecrypt(
    _In_ PRTW_ADAPTER Adapter,
    _Inout_updates_bytes_(*Length) PUCHAR Frame,
    _Inout_ PULONG Length)
{
    ULONG HeaderLength = RtwFrameHeaderLength(Frame, *Length);
    PUCHAR Body = Frame + HeaderLength;
    BOOLEAN Group = (Frame[4] & 0x01) != 0;
    ULONGLONG Pn = 0;
    UCHAR KeyId, Tk[16];
    BOOLEAN Valid;

    if (*Length < HeaderLength + RSNA_CCMP_HDR_LEN + RSNA_CCMP_MIC_LEN)
        return FALSE;

    KeyId = Body[3] >> 6;

    NdisAcquireSpinLock(&Adapter->Lock);
    Valid = Adapter->SoftwareCrypto && (Group ? Adapter->GroupKeyValid[KeyId] : Adapter->PairwiseKeyValid);
    if (Valid)
        RtlCopyMemory(Tk, Group ? Adapter->GroupKey[KeyId] : Adapter->PairwiseKey, sizeof(Tk));
    NdisReleaseSpinLock(&Adapter->Lock);
    if (!Valid)
        return FALSE;

    Valid = (RsnaCcmpDecrypt(Tk, Frame, HeaderLength, Body, *Length - HeaderLength, Body, &Pn) == 0);
    RtlSecureZeroMemory(Tk, sizeof(Tk));
    if (!Valid)
        return FALSE;

    NdisAcquireSpinLock(&Adapter->Lock);
    if (Group)
    {
        Valid = (Pn > Adapter->GroupRxPn[KeyId]);
        if (Valid)
            Adapter->GroupRxPn[KeyId] = Pn;
    }
    else
    {
        Valid = (Pn > Adapter->RxPn);
        if (Valid)
            Adapter->RxPn = Pn;
    }
    NdisReleaseSpinLock(&Adapter->Lock);
    if (!Valid)
        return FALSE;

    Frame[1] &= ~DOT11_FC1_PROTECTED;
    *Length -= RSNA_CCMP_HDR_LEN + RSNA_CCMP_MIC_LEN;
    return TRUE;
}

static VOID
RtwIndicateDataFrame(
    _In_ PRTW_ADAPTER Adapter,
    _In_reads_bytes_(Length) const UCHAR *Frame,
    _In_ ULONG Length,
    _In_ LONG Rssi)
{
    PRTW_RX_PACKET Packet;
    PNET_BUFFER_LIST Nbl;

    if (!Adapter->DataPathRunning || Adapter->Halting || !Adapter->RxNblPool)
        return;

    Packet = ExAllocatePoolWithTag(NonPagedPool, FIELD_OFFSET(RTW_RX_PACKET, Data) + Length, RTW_RX_CONTEXT_TAG);
    if (!Packet)
        return;

    RtlZeroMemory(&Packet->Context, sizeof(Packet->Context));
    Packet->Context.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    Packet->Context.Header.Revision = DOT11_EXTSTA_RECV_CONTEXT_REVISION_1;
    Packet->Context.Header.Size = sizeof(DOT11_EXTSTA_RECV_CONTEXT);
    Packet->Context.uReceiveFlags = DOT11_RECV_FLAG_RAW_PACKET;
    Packet->Context.uPhyId = 0;
    Packet->Context.uChCenterFrequency = RtwChannelToFrequency(Adapter->CurrentChannel);
    Packet->Context.usNumberOfMPDUsReceived = 1;
    Packet->Context.lRSSI = Rssi;
    Packet->Context.ucDataRate = 12;
    Packet->Length = Length;
    RtlCopyMemory(Packet->Data, Frame, Length);

    Packet->Mdl = NdisAllocateMdl(Adapter->MiniportAdapterHandle, Packet->Data, Length);
    if (!Packet->Mdl)
    {
        ExFreePoolWithTag(Packet, RTW_RX_CONTEXT_TAG);
        return;
    }

    Nbl = NdisAllocateNetBufferAndNetBufferList(Adapter->RxNblPool, 0, 0, Packet->Mdl, 0, Length);
    if (!Nbl)
    {
        NdisFreeMdl(Packet->Mdl);
        ExFreePoolWithTag(Packet, RTW_RX_CONTEXT_TAG);
        return;
    }

    Nbl->SourceHandle = Adapter->MiniportAdapterHandle;
    NET_BUFFER_LIST_INFO(Nbl, MediaSpecificInformation) = &Packet->Context;
    Nbl->MiniportReserved[0] = Packet;

    InterlockedIncrement(&Adapter->RxPending);
    Adapter->RxOk++;
    Adapter->RxBytes += Length;

    NdisMIndicateReceiveNetBufferLists(Adapter->MiniportAdapterHandle, Nbl, 0, 1, 0);
}

VOID
NTAPI
RtwMiniportReturnNetBufferLists(
    _In_ NDIS_HANDLE MiniportAdapterContext,
    _In_ PNET_BUFFER_LIST NetBufferLists,
    _In_ ULONG ReturnFlags)
{
    PRTW_ADAPTER Adapter = MiniportAdapterContext;
    PNET_BUFFER_LIST Nbl, Next;
    PRTW_RX_PACKET Packet;

    UNREFERENCED_PARAMETER(ReturnFlags);

    for (Nbl = NetBufferLists; Nbl; Nbl = Next)
    {
        Next = NET_BUFFER_LIST_NEXT_NBL(Nbl);
        Packet = Nbl->MiniportReserved[0];
        NdisFreeNetBufferList(Nbl);
        if (Packet)
        {
            if (Packet->Mdl)
                NdisFreeMdl(Packet->Mdl);
            ExFreePoolWithTag(Packet, RTW_RX_CONTEXT_TAG);
        }
        InterlockedDecrement(&Adapter->RxPending);
    }
}

VOID
RtwHandleRxPacket(
    _In_ PRTW_ADAPTER Adapter,
    _In_reads_bytes_(Length) PUCHAR Buffer,
    _In_ ULONG Length)
{
    PRTW88_RX_DESC Desc;
    ULONG PktLen, DrvInfoSize, Shift, HeaderOffset;
    BOOLEAN CrcErr, IsC2h;
    PUCHAR Frame;
    LONG Rssi = RTW_DEFAULT_RSSI;

    if (Length < RTW_RX_PKT_DESC_SIZE)
        return;

    Desc = (PRTW88_RX_DESC)Buffer;
    PktLen = Desc->W0 & 0x3FFFUL;
    CrcErr = (Desc->W0 & RTW_BIT(14)) != 0;
    DrvInfoSize = ((Desc->W0 >> 16) & 0x0FUL) * 8;
    Shift = (Desc->W0 >> 24) & 0x03UL;
    IsC2h = (Desc->W2 & RTW_BIT(28)) != 0;

    HeaderOffset = RTW_RX_PKT_DESC_SIZE + DrvInfoSize + Shift;
    if (PktLen == 0 || HeaderOffset + PktLen > Length)
        return;

    if (IsC2h)
        return;

    if (CrcErr || PktLen < 10 + DOT11_FCS_LENGTH)
    {
        Adapter->RxError++;
        return;
    }

    if (DrvInfoSize >= 24 && (Desc->W0 & RTW_BIT(26)))
    {
        static const CHAR LnaGain0[8] = { 22, 8, -6, -22, -31, -40, -46, -52 };
        static const CHAR LnaGain1[16] = { 10, 6, 2, -2, -6, -10, -14, -17,
                                           -20, -24, -28, -31, -34, -37, -40, -44 };
        const UCHAR *PhyStat = Buffer + RTW_RX_PKT_DESC_SIZE;
        UCHAR Page = PhyStat[0] & 0x0F;

        if (Page == 0)
        {
            ULONG W3 = RtwLe32(PhyStat + 12);
            ULONG Vga = (W3 >> 8) & 0x1FUL;
            ULONG Lna = (((W3 >> 23) & 1UL) << 3) | ((W3 >> 13) & 7UL);
            LONG LnaGain = (Adapter->RfeOption == 0) ? LnaGain0[Lna & 7] : LnaGain1[Lna & 15];
            Rssi = LnaGain - (LONG)(2 * Vga);
        }
        else if (Page == 1)
        {
            Rssi = (LONG)PhyStat[1] - 110;
        }

        if (Rssi < -100)
            Rssi = -100;
        if (Rssi > -10)
            Rssi = -10;
    }

    Frame = Buffer + HeaderOffset;
    PktLen -= DOT11_FCS_LENGTH;

    switch (Frame[0] & DOT11_FC0_TYPE_MASK)
    {
        case DOT11_FC0_TYPE_MGMT:
            RtwMlmeReceive(Adapter, Frame, PktLen, Rssi);
            break;

        case DOT11_FC0_TYPE_DATA:
            if (Frame[1] & DOT11_FC1_PROTECTED)
            {
                if (!RtwSoftwareDecrypt(Adapter, Frame, &PktLen))
                {
                    Adapter->RxError++;
                    return;
                }
            }
            if (Adapter->LinkState == RtwLinkAssociated)
                RtwIndicateDataFrame(Adapter, Frame, PktLen, Rssi);
            break;

        default:
            break;
    }
}
