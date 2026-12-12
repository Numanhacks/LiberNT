/*
 * PROJECT:     LiberNT Realtek RTL8821CE Native 802.11 Miniport
 * LICENSE:     GPL-3.0-or-later (https://spdx.org/licenses/GPL-3.0-or-later)
 * PURPOSE:     Station management: scanning, authentication and association
 * COPYRIGHT:   Copyright 2026 LiberNT Contributors
 */

#include "rtw8821ce.h"

#define NDEBUG
#include <debug.h>

#define RTW_BSS_EXPIRY_100NS            (60ULL * 10000000ULL)

static const UCHAR RtwBroadcast[RTW_ADDRESS_LENGTH] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
static const UCHAR RtwChannels2G[] = { 1, 6, 11, 2, 7, 12, 3, 8, 13, 4, 9, 5, 10 };
static const UCHAR RtwChannels5G[] = { 36, 40, 44, 48, 52, 56, 60, 64, 100, 104, 108, 112, 116, 120, 124, 128, 132, 136, 140, 149, 153, 157, 161, 165 };
static const UCHAR RtwRates2G[] = { 0x82, 0x84, 0x8B, 0x96, 0x0C, 0x12, 0x18, 0x24 };
static const UCHAR RtwExtRates2G[] = { 0x30, 0x48, 0x60, 0x6C };
static const UCHAR RtwRates5G[] = { 0x8C, 0x12, 0x98, 0x24, 0xB0, 0x48, 0x60, 0x6C };

ULONG
RtwFrameHeaderLength(
    _In_reads_bytes_(Length) const UCHAR *Frame,
    _In_ ULONG Length)
{
    ULONG HeaderLength = DOT11_HEADER_LENGTH;

    if (Length < 2)
        return Length;

    if ((Frame[0] & DOT11_FC0_TYPE_MASK) == DOT11_FC0_TYPE_CTRL)
        return min(Length, 16);

    if ((Frame[0] & DOT11_FC0_TYPE_MASK) == DOT11_FC0_TYPE_DATA)
    {
        if ((Frame[1] & (DOT11_FC1_TODS | DOT11_FC1_FROMDS)) == (DOT11_FC1_TODS | DOT11_FC1_FROMDS))
            HeaderLength += RTW_ADDRESS_LENGTH;
        if (Frame[0] & DOT11_QOS_SUBTYPE)
        {
            HeaderLength += 2;
            if (Frame[1] & 0x80)
                HeaderLength += 4;
        }
    }
    else if (Frame[1] & 0x80)
    {
        HeaderLength += 4;
    }

    return min(HeaderLength, Length);
}

ULONG
RtwChannelToFrequency(
    _In_ ULONG Channel)
{
    if (Channel == 14)
        return 2484;
    if (Channel < 14)
        return 2407 + Channel * 5;
    return 5000 + Channel * 5;
}

VOID
RtwIndicateDot11Status(
    _In_ PRTW_ADAPTER Adapter,
    _In_ NDIS_STATUS StatusCode,
    _In_reads_bytes_opt_(BufferSize) PVOID Buffer,
    _In_ ULONG BufferSize)
{
    NDIS_STATUS_INDICATION Indication;

    RtlZeroMemory(&Indication, sizeof(Indication));
    Indication.Header.Type = NDIS_OBJECT_TYPE_STATUS_INDICATION;
    Indication.Header.Revision = NDIS_STATUS_INDICATION_REVISION_1;
    Indication.Header.Size = sizeof(NDIS_STATUS_INDICATION);
    Indication.SourceHandle = Adapter->MiniportAdapterHandle;
    Indication.StatusCode = StatusCode;
    Indication.StatusBuffer = Buffer;
    Indication.StatusBufferSize = BufferSize;
    NdisMIndicateStatusEx(Adapter->MiniportAdapterHandle, &Indication);
}

VOID
RtwIndicateLinkState(
    _In_ PRTW_ADAPTER Adapter,
    _In_ BOOLEAN Connected)
{
    NDIS_LINK_STATE LinkState;

    RtlZeroMemory(&LinkState, sizeof(LinkState));
    LinkState.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    LinkState.Header.Revision = NDIS_LINK_STATE_REVISION_1;
    LinkState.Header.Size = sizeof(NDIS_LINK_STATE);
    LinkState.MediaConnectState = Connected ? MediaConnectStateConnected : MediaConnectStateDisconnected;
    LinkState.MediaDuplexState = MediaDuplexStateFull;
    LinkState.XmitLinkSpeed = Connected ? RTW_LINK_SPEED_BPS : NDIS_LINK_SPEED_UNKNOWN;
    LinkState.RcvLinkSpeed = Connected ? RTW_LINK_SPEED_BPS : NDIS_LINK_SPEED_UNKNOWN;
    RtwIndicateDot11Status(Adapter, NDIS_STATUS_LINK_STATE, &LinkState, sizeof(LinkState));
}

static const UCHAR *
RtwFindIe(
    _In_reads_bytes_(Length) const UCHAR *Ies,
    _In_ ULONG Length,
    _In_ UCHAR Id)
{
    ULONG Offset = 0;

    while (Offset + 2 <= Length)
    {
        if (Offset + 2 + Ies[Offset + 1] > Length)
            return NULL;
        if (Ies[Offset] == Id)
            return Ies + Offset;
        Offset += 2 + Ies[Offset + 1];
    }

    return NULL;
}

VOID
RtwFlushBssTable(
    _In_ PRTW_ADAPTER Adapter)
{
    NdisAcquireSpinLock(&Adapter->Lock);
    RtlZeroMemory(Adapter->BssTable, sizeof(Adapter->BssTable));
    NdisReleaseSpinLock(&Adapter->Lock);
}

static VOID
RtwRecordBss(
    _In_ PRTW_ADAPTER Adapter,
    _In_reads_bytes_(Length) const UCHAR *Frame,
    _In_ ULONG Length,
    _In_ LONG Rssi)
{
    const UCHAR *Bssid, *Ies, *SsidIe, *DsIe;
    ULONG IeLength, Channel, i, Slot = RTW_MAX_BSS;
    LARGE_INTEGER Now, Oldest;
    USHORT BeaconInterval, Capability;
    ULONGLONG Timestamp;

    if (Length < DOT11_HEADER_LENGTH + 12)
        return;

    Bssid = Frame + 16;
    Timestamp = (ULONGLONG)RtwLe32(Frame + 24) | ((ULONGLONG)RtwLe32(Frame + 28) << 32);
    BeaconInterval = RtwLe16(Frame + 32);
    Capability = RtwLe16(Frame + 34);
    Ies = Frame + 36;
    IeLength = Length - 36;
    if (IeLength > RTW_MAX_IE_BYTES)
        IeLength = RTW_MAX_IE_BYTES;

    Channel = Adapter->CurrentChannel;
    DsIe = RtwFindIe(Ies, IeLength, DOT11_IE_DS_PARAMS);
    if (DsIe && DsIe[1] >= 1 && DsIe[2] >= 1 && DsIe[2] <= 14)
        Channel = DsIe[2];

    SsidIe = RtwFindIe(Ies, IeLength, DOT11_IE_SSID);
    KeQuerySystemTime(&Now);
    Oldest = Now;

    NdisAcquireSpinLock(&Adapter->Lock);
    for (i = 0; i < RTW_MAX_BSS; i++)
    {
        if (Adapter->BssTable[i].Valid &&
            RtlEqualMemory(Adapter->BssTable[i].Bssid, Bssid, RTW_ADDRESS_LENGTH))
        {
            Slot = i;
            break;
        }
        if (!Adapter->BssTable[i].Valid && Slot == RTW_MAX_BSS)
        {
            Slot = i;
        }
    }

    if (Slot == RTW_MAX_BSS)
    {
        Slot = 0;
        for (i = 0; i < RTW_MAX_BSS; i++)
        {
            if (Adapter->BssTable[i].LastSeen.QuadPart < Oldest.QuadPart)
            {
                Oldest = Adapter->BssTable[i].LastSeen;
                Slot = i;
            }
        }
    }

    Adapter->BssTable[Slot].Valid = TRUE;
    RtlCopyMemory(Adapter->BssTable[Slot].Bssid, Bssid, RTW_ADDRESS_LENGTH);
    if (SsidIe && SsidIe[1] <= DOT11_SSID_MAX_LENGTH)
    {
        BOOLEAN AllZero = TRUE;
        ULONG k;
        for (k = 0; k < SsidIe[1]; k++)
        {
            if (SsidIe[2 + k] != 0)
            {
                AllZero = FALSE;
                break;
            }
        }
        if (AllZero)
        {
            Adapter->BssTable[Slot].SsidLength = 0;
        }
        else
        {
            Adapter->BssTable[Slot].SsidLength = SsidIe[1];
            RtlCopyMemory(Adapter->BssTable[Slot].Ssid, SsidIe + 2, SsidIe[1]);
        }
    }
    Adapter->BssTable[Slot].Channel = Channel;
    Adapter->BssTable[Slot].BeaconInterval = BeaconInterval;
    Adapter->BssTable[Slot].Capability = Capability;
    Adapter->BssTable[Slot].Rssi = Rssi;
    Adapter->BssTable[Slot].Timestamp = Timestamp;
    Adapter->BssTable[Slot].LastSeen = Now;
    Adapter->BssTable[Slot].IeLength = IeLength;
    RtlCopyMemory(Adapter->BssTable[Slot].Ies, Ies, IeLength);
    NdisReleaseSpinLock(&Adapter->Lock);
}

ULONG
RtwBuildBssList(
    _In_ PRTW_ADAPTER Adapter,
    _Out_writes_bytes_opt_(Length) PUCHAR Buffer,
    _In_ ULONG Length,
    _Out_ PULONG Needed)
{
    PDOT11_BYTE_ARRAY Array = (PDOT11_BYTE_ARRAY)Buffer;
    ULONG Required = FIELD_OFFSET(DOT11_BYTE_ARRAY, ucBuffer);
    ULONG Offset = 0, i, EntrySize;
    LARGE_INTEGER Now;

    KeQuerySystemTime(&Now);

    NdisAcquireSpinLock(&Adapter->Lock);
    for (i = 0; i < RTW_MAX_BSS; i++)
    {
        PRTW_BSS Bss = &Adapter->BssTable[i];
        if (!Bss->Valid)
            continue;
        if ((ULONGLONG)(Now.QuadPart - Bss->LastSeen.QuadPart) > RTW_BSS_EXPIRY_100NS)
            continue;

        EntrySize = FIELD_OFFSET(DOT11_BSS_ENTRY, ucBuffer) + Bss->IeLength;
        Required += EntrySize;
    }

    *Needed = Required;
    if (!Buffer || Length < Required)
    {
        NdisReleaseSpinLock(&Adapter->Lock);
        return 0;
    }

    RtlZeroMemory(Buffer, Required);
    Array->Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    Array->Header.Revision = DOT11_BSS_ENTRY_BYTE_ARRAY_REVISION_1;
    Array->Header.Size = sizeof(DOT11_BYTE_ARRAY);

    for (i = 0; i < RTW_MAX_BSS; i++)
    {
        PRTW_BSS Bss = &Adapter->BssTable[i];
        PDOT11_BSS_ENTRY Entry;

        if (!Bss->Valid)
            continue;
        if ((ULONGLONG)(Now.QuadPart - Bss->LastSeen.QuadPart) > RTW_BSS_EXPIRY_100NS)
            continue;

        Entry = (PDOT11_BSS_ENTRY)(Array->ucBuffer + Offset);
        Entry->uPhyId = 0;
        Entry->PhySpecificInfo.uChCenterFrequency = RtwChannelToFrequency(Bss->Channel);
        RtlCopyMemory(Entry->dot11BSSID, Bss->Bssid, RTW_ADDRESS_LENGTH);
        Entry->dot11BSSType = dot11_BSS_type_infrastructure;
        Entry->lRSSI = Bss->Rssi;
        Entry->uLinkQuality = (Bss->Rssi <= -100) ? 0 : (Bss->Rssi >= -50 ? 100 : (ULONG)((Bss->Rssi + 100) * 2));
        Entry->bInRegDomain = TRUE;
        Entry->usBeaconPeriod = Bss->BeaconInterval;
        Entry->ullTimestamp = Bss->Timestamp;
        Entry->ullHostTimestamp = (ULONGLONG)Bss->LastSeen.QuadPart;
        Entry->usCapabilityInformation = Bss->Capability;
        Entry->uBufferLength = Bss->IeLength;
        if (Bss->IeLength)
            RtlCopyMemory(Entry->ucBuffer, Bss->Ies, Bss->IeLength);

        EntrySize = FIELD_OFFSET(DOT11_BSS_ENTRY, ucBuffer) + Bss->IeLength;
        Offset += EntrySize;
    }

    Array->uNumOfBytes = Offset;
    Array->uTotalNumOfBytes = Offset;
    NdisReleaseSpinLock(&Adapter->Lock);
    return FIELD_OFFSET(DOT11_BYTE_ARRAY, ucBuffer) + Offset;
}

static VOID
RtwSendProbeRequest(
    _In_ PRTW_ADAPTER Adapter,
    _In_ UCHAR Channel)
{
    UCHAR Frame[128];
    ULONG Pos = 0;
    USHORT Seq;

    RtlZeroMemory(Frame, sizeof(Frame));
    Frame[0] = DOT11_FC0_TYPE_MGMT | DOT11_FC0_SUBTYPE_PROBE_REQ;
    RtlCopyMemory(Frame + 4, RtwBroadcast, RTW_ADDRESS_LENGTH);
    RtlCopyMemory(Frame + 10, Adapter->CurrentAddress, RTW_ADDRESS_LENGTH);
    RtlCopyMemory(Frame + 16, RtwBroadcast, RTW_ADDRESS_LENGTH);
    Seq = (USHORT)((Adapter->SequenceNumber++ & 0x0FFF) << 4);
    RtwPutLe16(Frame + 22, Seq);
    Pos = DOT11_HEADER_LENGTH;

    Frame[Pos++] = DOT11_IE_SSID;
    Frame[Pos++] = 0;

    if (Channel <= 14)
    {
        Frame[Pos++] = DOT11_IE_RATES;
        Frame[Pos++] = sizeof(RtwRates2G);
        RtlCopyMemory(Frame + Pos, RtwRates2G, sizeof(RtwRates2G));
        Pos += sizeof(RtwRates2G);

        Frame[Pos++] = DOT11_IE_EXT_RATES;
        Frame[Pos++] = sizeof(RtwExtRates2G);
        RtlCopyMemory(Frame + Pos, RtwExtRates2G, sizeof(RtwExtRates2G));
        Pos += sizeof(RtwExtRates2G);

        Frame[Pos++] = DOT11_IE_DS_PARAMS;
        Frame[Pos++] = 1;
        Frame[Pos++] = Channel;
    }
    else
    {
        Frame[Pos++] = DOT11_IE_RATES;
        Frame[Pos++] = sizeof(RtwRates5G);
        RtlCopyMemory(Frame + Pos, RtwRates5G, sizeof(RtwRates5G));
        Pos += sizeof(RtwRates5G);
    }

    RtwTxFrame(Adapter, Frame, Pos, TRUE);
}

VOID
RtwPerformScan(
    _In_ PRTW_ADAPTER Adapter)
{
    ULONG SavedChannel = Adapter->CurrentChannel;
    ULONG i, BssCount = 0;
    LARGE_INTEGER Dwell;
    NDIS_STATUS ScanStatus = NDIS_STATUS_SUCCESS;

    Dwell.QuadPart = -1200000LL; /* 120 ms per channel (> 102.4 ms beacon interval) */

    for (i = 0; i < RTL_NUMBER_OF(RtwChannels2G) && !Adapter->Halting; i++)
    {
        RtwSetChannel(Adapter, RtwChannels2G[i], RTW_BW_20M);
        RtwSendProbeRequest(Adapter, RtwChannels2G[i]);
        KeDelayExecutionThread(KernelMode, FALSE, &Dwell);
        RtwPciReapRx(Adapter);
    }

    for (i = 0; i < RTL_NUMBER_OF(RtwChannels5G) && !Adapter->Halting; i++)
    {
        RtwSetChannel(Adapter, RtwChannels5G[i], RTW_BW_20M);
        RtwSendProbeRequest(Adapter, RtwChannels5G[i]);
        KeDelayExecutionThread(KernelMode, FALSE, &Dwell);
        RtwPciReapRx(Adapter);
    }

    RtwSetChannel(Adapter, (UCHAR)SavedChannel, RTW_BW_20M);

    NdisAcquireSpinLock(&Adapter->Lock);
    for (i = 0; i < RTW_MAX_BSS; i++)
    {
        if (Adapter->BssTable[i].Valid)
            BssCount++;
    }
    NdisReleaseSpinLock(&Adapter->Lock);

    DPRINT1("RTW8821CE: scan done bss=%lu rxOk=%llu rxErr=%llu hwWp=%lu hisr0=0x%08lx\n",
            BssCount, Adapter->RxOk, Adapter->RxError,
            (RtwRead32(Adapter, RTK_PCI_RXBD_IDX_MPDUQ) >> 16) & TRX_BD_IDX_MASK,
            RtwRead32(Adapter, RTK_PCI_HISR0));

    RtwIndicateDot11Status(Adapter, NDIS_STATUS_DOT11_SCAN_CONFIRM, &ScanStatus, sizeof(ScanStatus));
}

static VOID
RtwSendAuthFrame(
    _In_ PRTW_ADAPTER Adapter,
    _In_reads_bytes_(6) const UCHAR *Bssid)
{
    UCHAR Frame[64];
    USHORT Seq;

    RtlZeroMemory(Frame, sizeof(Frame));
    Frame[0] = DOT11_FC0_TYPE_MGMT | DOT11_FC0_SUBTYPE_AUTH;
    RtlCopyMemory(Frame + 4, Bssid, RTW_ADDRESS_LENGTH);
    RtlCopyMemory(Frame + 10, Adapter->CurrentAddress, RTW_ADDRESS_LENGTH);
    RtlCopyMemory(Frame + 16, Bssid, RTW_ADDRESS_LENGTH);
    Seq = (USHORT)((Adapter->SequenceNumber++ & 0x0FFF) << 4);
    RtwPutLe16(Frame + 22, Seq);
    RtwPutLe16(Frame + 24, 0); /* Open System */
    RtwPutLe16(Frame + 26, 1); /* Transaction 1 */
    RtwPutLe16(Frame + 28, 0); /* Status 0 */
    RtwTxFrame(Adapter, Frame, 30, TRUE);
}

static VOID
RtwSendAssocRequest(
    _In_ PRTW_ADAPTER Adapter,
    _In_ PRTW_BSS Bss)
{
    static const UCHAR RsnWpa2Ccmp[] = {
        0x30, 0x14,
        0x01, 0x00,
        0x00, 0x0F, 0xAC, 0x04,
        0x01, 0x00, 0x00, 0x0F, 0xAC, 0x04,
        0x01, 0x00, 0x00, 0x0F, 0xAC, 0x02,
        0x00, 0x00
    };
    UCHAR Frame[256];
    ULONG Pos = 0, IeStart;
    USHORT Seq;
    const UCHAR *RsnIe;

    RtlZeroMemory(Frame, sizeof(Frame));
    Frame[0] = DOT11_FC0_TYPE_MGMT | DOT11_FC0_SUBTYPE_ASSOC_REQ;
    RtlCopyMemory(Frame + 4, Bss->Bssid, RTW_ADDRESS_LENGTH);
    RtlCopyMemory(Frame + 10, Adapter->CurrentAddress, RTW_ADDRESS_LENGTH);
    RtlCopyMemory(Frame + 16, Bss->Bssid, RTW_ADDRESS_LENGTH);
    Seq = (USHORT)((Adapter->SequenceNumber++ & 0x0FFF) << 4);
    RtwPutLe16(Frame + 22, Seq);
    RtwPutLe16(Frame + 24, (USHORT)(Bss->Capability & 0x0431));
    RtwPutLe16(Frame + 26, 10);
    Pos = 28;
    IeStart = Pos;

    Frame[Pos++] = DOT11_IE_SSID;
    Frame[Pos++] = (UCHAR)Bss->SsidLength;
    if (Bss->SsidLength)
    {
        RtlCopyMemory(Frame + Pos, Bss->Ssid, Bss->SsidLength);
        Pos += Bss->SsidLength;
    }

    if (Bss->Channel <= 14)
    {
        Frame[Pos++] = DOT11_IE_RATES;
        Frame[Pos++] = sizeof(RtwRates2G);
        RtlCopyMemory(Frame + Pos, RtwRates2G, sizeof(RtwRates2G));
        Pos += sizeof(RtwRates2G);

        Frame[Pos++] = DOT11_IE_EXT_RATES;
        Frame[Pos++] = sizeof(RtwExtRates2G);
        RtlCopyMemory(Frame + Pos, RtwExtRates2G, sizeof(RtwExtRates2G));
        Pos += sizeof(RtwExtRates2G);
    }
    else
    {
        Frame[Pos++] = DOT11_IE_RATES;
        Frame[Pos++] = sizeof(RtwRates5G);
        RtlCopyMemory(Frame + Pos, RtwRates5G, sizeof(RtwRates5G));
        Pos += sizeof(RtwRates5G);
    }

    if (Adapter->AuthAlgorithm == DOT11_AUTH_ALGO_RSNA_PSK ||
        Adapter->AuthAlgorithm == DOT11_AUTH_ALGO_RSNA)
    {
        RtlCopyMemory(Frame + Pos, RsnWpa2Ccmp, sizeof(RsnWpa2Ccmp));
        Pos += sizeof(RsnWpa2Ccmp);
    }
    else
    {
        RsnIe = RtwFindIe(Bss->Ies, Bss->IeLength, DOT11_IE_RSN);
        if (RsnIe && Pos + 2 + RsnIe[1] <= sizeof(Frame))
        {
            RtlCopyMemory(Frame + Pos, RsnIe, 2 + RsnIe[1]);
            Pos += 2 + RsnIe[1];
        }
    }

    Adapter->AssocRequestIeLength = min(Pos - IeStart, sizeof(Adapter->AssocRequestIes));
    RtlCopyMemory(Adapter->AssocRequestIes, Frame + IeStart, Adapter->AssocRequestIeLength);

    RtwTxFrame(Adapter, Frame, Pos, TRUE);
}

VOID
RtwMlmeReceive(
    _In_ PRTW_ADAPTER Adapter,
    _In_reads_bytes_(Length) const UCHAR *Frame,
    _In_ ULONG Length,
    _In_ LONG Rssi)
{
    UCHAR Subtype;

    if (Length < DOT11_HEADER_LENGTH)
        return;

    Subtype = Frame[0] & DOT11_FC0_SUBTYPE_MASK;
    switch (Subtype)
    {
        case DOT11_FC0_SUBTYPE_BEACON:
        case DOT11_FC0_SUBTYPE_PROBE_RESP:
            RtwRecordBss(Adapter, Frame, Length, Rssi);
            break;

        case DOT11_FC0_SUBTYPE_AUTH:
            if (Adapter->LinkState == RtwLinkAuthenticating &&
                Length >= 30 &&
                RtlEqualMemory(Frame + 16, Adapter->CurrentBssid, RTW_ADDRESS_LENGTH))
            {
                Adapter->LastAuthStatus = RtwLe16(Frame + 28);
                KeSetEvent(&Adapter->AssocEvent, IO_NETWORK_INCREMENT, FALSE);
            }
            break;

        case DOT11_FC0_SUBTYPE_ASSOC_RESP:
            if (Adapter->LinkState == RtwLinkAssociating &&
                Length >= 30 &&
                RtlEqualMemory(Frame + 16, Adapter->CurrentBssid, RTW_ADDRESS_LENGTH))
            {
                Adapter->LastAssocStatus = RtwLe16(Frame + 26);
                Adapter->AssociationId = (USHORT)(RtwLe16(Frame + 28) & 0x3FFF);
                Adapter->AssocResponseIeLength = min(Length - 30, sizeof(Adapter->AssocResponseIes));
                if (Adapter->AssocResponseIeLength)
                    RtlCopyMemory(Adapter->AssocResponseIes, Frame + 30, Adapter->AssocResponseIeLength);
                KeSetEvent(&Adapter->AssocEvent, IO_NETWORK_INCREMENT, FALSE);
            }
            break;

        case DOT11_FC0_SUBTYPE_DEAUTH:
        case DOT11_FC0_SUBTYPE_DISASSOC:
            if (Adapter->LinkState == RtwLinkAssociated &&
                RtlEqualMemory(Frame + 16, Adapter->CurrentBssid, RTW_ADDRESS_LENGTH))
            {
                Adapter->DisconnectPending = TRUE;
                RtwWakeCommand(Adapter);
            }
            break;

        default:
            break;
    }
}

VOID
RtwPerformConnect(
    _In_ PRTW_ADAPTER Adapter)
{
    RTW_BSS Target;
    BOOLEAN Found = FALSE;
    ULONG i;
    LARGE_INTEGER Timeout;
    DOT11_CONNECTION_START_PARAMETERS ConnStart;
    DOT11_CONNECTION_COMPLETION_PARAMETERS ConnDone;
    DOT11_ASSOCIATION_START_PARAMETERS AssocStart;
    DOT11_ASSOCIATION_COMPLETION_PARAMETERS AssocDone;

    RtlZeroMemory(&Target, sizeof(Target));
    NdisAcquireSpinLock(&Adapter->Lock);
    for (i = 0; i < RTW_MAX_BSS; i++)
    {
        PRTW_BSS Bss = &Adapter->BssTable[i];
        if (!Bss->Valid)
            continue;
        if (Adapter->HasDesiredBssid && !RtlEqualMemory(Bss->Bssid, Adapter->DesiredBssid, RTW_ADDRESS_LENGTH))
            continue;
        if (Adapter->DesiredSsidLength > 0 &&
            (Bss->SsidLength != Adapter->DesiredSsidLength ||
             !RtlEqualMemory(Bss->Ssid, Adapter->DesiredSsid, Adapter->DesiredSsidLength)))
            continue;
        if (!Found || Bss->Rssi > Target.Rssi)
        {
            Target = *Bss;
            Found = TRUE;
        }
    }
    NdisReleaseSpinLock(&Adapter->Lock);

    RtlZeroMemory(&ConnStart, sizeof(ConnStart));
    ConnStart.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    ConnStart.Header.Revision = DOT11_CONNECTION_START_PARAMETERS_REVISION_1;
    ConnStart.Header.Size = sizeof(ConnStart);
    ConnStart.BSSType = dot11_BSS_type_infrastructure;
    RtwIndicateDot11Status(Adapter, NDIS_STATUS_DOT11_CONNECTION_START, &ConnStart, sizeof(ConnStart));

    if (!Found)
        goto FailConnect;

    RtlCopyMemory(Adapter->CurrentBssid, Target.Bssid, RTW_ADDRESS_LENGTH);
    RtwSetBssid(Adapter, Target.Bssid);
    RtwSetChannel(Adapter, (UCHAR)Target.Channel, RTW_BW_20M);

    RtlZeroMemory(&AssocStart, sizeof(AssocStart));
    AssocStart.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    AssocStart.Header.Revision = DOT11_ASSOCIATION_START_PARAMETERS_REVISION_1;
    AssocStart.Header.Size = sizeof(AssocStart);
    AssocStart.SSID.uSSIDLength = Target.SsidLength;
    if (Target.SsidLength)
        RtlCopyMemory(AssocStart.SSID.ucSSID, Target.Ssid, Target.SsidLength);
    RtlCopyMemory(AssocStart.MacAddr, Target.Bssid, RTW_ADDRESS_LENGTH);
    RtwIndicateDot11Status(Adapter, NDIS_STATUS_DOT11_ASSOCIATION_START, &AssocStart, sizeof(AssocStart));

    Timeout.QuadPart = -5000000LL; /* 500 ms per attempt */
    {
        ULONG Try;
        BOOLEAN Authed = FALSE, Assoced = FALSE;

        for (Try = 0; Try < 3 && !Authed; Try++)
        {
            Adapter->LinkState = RtwLinkAuthenticating;
            Adapter->LastAuthStatus = 0xFFFF;
            KeClearEvent(&Adapter->AssocEvent);
            RtwSendAuthFrame(Adapter, Target.Bssid);
            if (KeWaitForSingleObject(&Adapter->AssocEvent, Executive, KernelMode, FALSE, &Timeout) == STATUS_SUCCESS &&
                Adapter->LastAuthStatus == 0)
                Authed = TRUE;
        }
        if (!Authed)
        {
            DPRINT1("RTW8821CE: auth failed status=0x%x ch=%lu\n", Adapter->LastAuthStatus, Target.Channel);
            goto FailAssoc;
        }

        for (Try = 0; Try < 3 && !Assoced; Try++)
        {
            Adapter->LinkState = RtwLinkAssociating;
            Adapter->LastAssocStatus = 0xFFFF;
            Adapter->AssocResponseIeLength = 0;
            KeClearEvent(&Adapter->AssocEvent);
            RtwSendAssocRequest(Adapter, &Target);
            if (KeWaitForSingleObject(&Adapter->AssocEvent, Executive, KernelMode, FALSE, &Timeout) == STATUS_SUCCESS &&
                Adapter->LastAssocStatus == 0)
                Assoced = TRUE;
        }
        if (!Assoced)
        {
            DPRINT1("RTW8821CE: assoc failed status=0x%x ch=%lu\n", Adapter->LastAssocStatus, Target.Channel);
            goto FailAssoc;
        }
    }

    Adapter->LinkState = RtwLinkAssociated;

    {
        ULONG AssocBufSize = sizeof(DOT11_ASSOCIATION_COMPLETION_PARAMETERS) +
                             Adapter->AssocRequestIeLength +
                             Adapter->AssocResponseIeLength;
        PDOT11_ASSOCIATION_COMPLETION_PARAMETERS AssocParams;
        PUCHAR Tail;

        AssocParams = ExAllocatePoolWithTag(NonPagedPool, AssocBufSize, RTW_TAG);
        if (AssocParams)
        {
            RtlZeroMemory(AssocParams, AssocBufSize);
            AssocParams->Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
            AssocParams->Header.Revision = DOT11_ASSOCIATION_COMPLETION_PARAMETERS_REVISION_1;
            AssocParams->Header.Size = sizeof(*AssocParams);
            RtlCopyMemory(AssocParams->MacAddr, Target.Bssid, RTW_ADDRESS_LENGTH);
            AssocParams->uStatus = DOT11_ASSOC_STATUS_SUCCESS;
            AssocParams->AuthAlgo = Adapter->AuthAlgorithm;
            AssocParams->UnicastCipher = Adapter->UnicastCipher;
            AssocParams->MulticastCipher = Adapter->MulticastCipher;
            AssocParams->bPortAuthorized = (Adapter->AuthAlgorithm == DOT11_AUTH_ALGO_80211_OPEN);
            AssocParams->DSInfo = DOT11_DS_UNKNOWN;
            Tail = (PUCHAR)(AssocParams + 1);
            if (Adapter->AssocRequestIeLength)
            {
                AssocParams->uAssocReqOffset = sizeof(*AssocParams);
                AssocParams->uAssocReqSize = Adapter->AssocRequestIeLength;
                RtlCopyMemory(Tail, Adapter->AssocRequestIes, Adapter->AssocRequestIeLength);
            }
            if (Adapter->AssocResponseIeLength)
            {
                AssocParams->uAssocRespOffset = sizeof(*AssocParams) + Adapter->AssocRequestIeLength;
                AssocParams->uAssocRespSize = Adapter->AssocResponseIeLength;
                RtlCopyMemory(Tail + Adapter->AssocRequestIeLength, Adapter->AssocResponseIes, Adapter->AssocResponseIeLength);
            }
            RtwIndicateDot11Status(Adapter, NDIS_STATUS_DOT11_ASSOCIATION_COMPLETION, AssocParams, AssocBufSize);
            ExFreePoolWithTag(AssocParams, RTW_TAG);
        }
    }

    RtlZeroMemory(&ConnDone, sizeof(ConnDone));
    ConnDone.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    ConnDone.Header.Revision = DOT11_CONNECTION_COMPLETION_PARAMETERS_REVISION_1;
    ConnDone.Header.Size = sizeof(ConnDone);
    ConnDone.uStatus = DOT11_CONNECTION_STATUS_SUCCESS;
    RtwIndicateDot11Status(Adapter, NDIS_STATUS_DOT11_CONNECTION_COMPLETION, &ConnDone, sizeof(ConnDone));
    RtwIndicateLinkState(Adapter, TRUE);
    DPRINT1("RTW8821CE: associated to %.*s ch=%lu aid=%u\n",
            (int)Target.SsidLength, Target.Ssid, Target.Channel, Adapter->AssociationId);
    return;

FailAssoc:
    Adapter->LinkState = RtwLinkIdle;
    RtlZeroMemory(&AssocDone, sizeof(AssocDone));
    AssocDone.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    AssocDone.Header.Revision = DOT11_ASSOCIATION_COMPLETION_PARAMETERS_REVISION_1;
    AssocDone.Header.Size = sizeof(AssocDone);
    RtlCopyMemory(AssocDone.MacAddr, Target.Bssid, RTW_ADDRESS_LENGTH);
    AssocDone.uStatus = DOT11_ASSOC_STATUS_FAILURE;
    RtwIndicateDot11Status(Adapter, NDIS_STATUS_DOT11_ASSOCIATION_COMPLETION, &AssocDone, sizeof(AssocDone));

FailConnect:
    Adapter->LinkState = RtwLinkIdle;
    RtlZeroMemory(&ConnDone, sizeof(ConnDone));
    ConnDone.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    ConnDone.Header.Revision = DOT11_CONNECTION_COMPLETION_PARAMETERS_REVISION_1;
    ConnDone.Header.Size = sizeof(ConnDone);
    ConnDone.uStatus = DOT11_CONNECTION_STATUS_CANDIDATE_LIST_EXHAUSTED;
    RtwIndicateDot11Status(Adapter, NDIS_STATUS_DOT11_CONNECTION_COMPLETION, &ConnDone, sizeof(ConnDone));
}

VOID
RtwPerformDisconnect(
    _In_ PRTW_ADAPTER Adapter)
{
    DOT11_DISASSOCIATION_PARAMETERS Disassoc;

    if (Adapter->LinkState == RtwLinkIdle)
        return;

    Adapter->LinkState = RtwLinkIdle;
    NdisAcquireSpinLock(&Adapter->Lock);
    Adapter->PairwiseKeyValid = FALSE;
    RtlSecureZeroMemory(Adapter->PairwiseKey, sizeof(Adapter->PairwiseKey));
    RtlZeroMemory(Adapter->GroupKeyValid, sizeof(Adapter->GroupKeyValid));
    RtlSecureZeroMemory(Adapter->GroupKey, sizeof(Adapter->GroupKey));
    Adapter->TxPn = 0;
    Adapter->RxPn = 0;
    NdisReleaseSpinLock(&Adapter->Lock);

    RtlZeroMemory(&Disassoc, sizeof(Disassoc));
    Disassoc.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    Disassoc.Header.Revision = DOT11_DISASSOCIATION_PARAMETERS_REVISION_1;
    Disassoc.Header.Size = sizeof(Disassoc);
    RtlCopyMemory(Disassoc.MacAddr, Adapter->CurrentBssid, RTW_ADDRESS_LENGTH);
    Disassoc.uReason = DOT11_DISASSOC_REASON_OS;
    RtwIndicateDot11Status(Adapter, NDIS_STATUS_DOT11_DISASSOCIATION, &Disassoc, sizeof(Disassoc));
    RtwIndicateLinkState(Adapter, FALSE);
}

VOID
RtwPerformReset(
    _In_ PRTW_ADAPTER Adapter)
{
    RtwPerformDisconnect(Adapter);
    RtwFlushBssTable(Adapter);
    RtwSetChannel(Adapter, 1, RTW_BW_20M);
}
